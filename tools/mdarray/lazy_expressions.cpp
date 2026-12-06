// Lazy expressions measured (charter §4.2, design/decisions.md S12 and S19).
//
// Four ways to evaluate `r = a + b + c` and `x = x + s * y` on dynamic arrays, against the
// hand-written loop, in time per element and in allocations per statement:
//
//   (a) eager       each operator returns a new array: two loops and a temporary;
//   (b) reuse       eager, but an operator whose operand is an rvalue array adds into its storage;
//   (c) owning      lazy expressions that own their operands (shared storage, copy on write,
//                   atomic reference count), fused into one loop; the shape of charter §4.2;
//   (d) borrowing   lazy expressions that hold references, fused into one loop (the fallback of
//                   charter §4.2, where naming an expression is refused).
//
// Also measured: writing every element through `r[i] = …` on a copy-on-write array (each
// non-const access checks that the storage is not shared: by the atomic count, or by a flag of
// the handle) against a uniquely owned one.
//
// Self-contained on purpose: the library implements only the form chosen from these figures; the
// rows "lever" measure that form as implemented (lever::mdarray, design/decisions.md S19).
// Build (Apple Clang): clang++ -std=c++23 -O2 -DNDEBUG -Iinclude tools/mdarray/lazy_expressions.cpp
// Run: ./a.out [double|rational]

#include <lever/mdarray.hpp>
#include <lever/rational.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <utility>

// --- Allocation counter --------------------------------------------------------------------------

namespace {
std::size_t allocations = 0;
}

void* operator new(std::size_t n) {
    ++allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace bench {

// --- Uniquely owned array: (a), (b), (d) and the hand-written loop -------------------------------

template <class T>
class owned {
public:
    explicit owned(std::size_t n) : n_(n), p_(new T[n]()) {}
    owned(owned const& o) : owned(o.n_) { std::copy(o.p_, o.p_ + n_, p_); }
    owned(owned&& o) noexcept : n_(std::exchange(o.n_, 0)), p_(std::exchange(o.p_, nullptr)) {}
    owned& operator=(owned o) noexcept {
        std::swap(n_, o.n_);
        std::swap(p_, o.p_);
        return *this;
    }
    ~owned() { delete[] p_; }
    std::size_t size() const { return n_; }
    T& operator[](std::size_t i) { return p_[i]; }
    T const& operator[](std::size_t i) const { return p_[i]; }
    T* data() { return p_; }
    T const* data() const { return p_; }

private:
    std::size_t n_;
    T* p_;
};

// (a) eager.
namespace eager {
template <class T> owned<T> operator+(owned<T> const& x, owned<T> const& y) {
    owned<T> r(x.size());
    for (std::size_t i = 0; i < r.size(); ++i) r[i] = x[i] + y[i];
    return r;
}
template <class T> owned<T> operator*(T const& s, owned<T> const& y) {
    owned<T> r(y.size());
    for (std::size_t i = 0; i < r.size(); ++i) r[i] = s * y[i];
    return r;
}
} // namespace eager

// (b) eager, reusing an rvalue operand's storage.
namespace reuse {
template <class T> owned<T> operator+(owned<T> const& x, owned<T> const& y) { return eager::operator+(x, y); }
template <class T> owned<T> operator+(owned<T>&& x, owned<T> const& y) {
    for (std::size_t i = 0; i < x.size(); ++i) x[i] = x[i] + y[i];
    return std::move(x);
}
template <class T> owned<T> operator+(owned<T> const& x, owned<T>&& y) {
    for (std::size_t i = 0; i < y.size(); ++i) y[i] = x[i] + y[i];
    return std::move(y);
}
template <class T> owned<T> operator+(owned<T>&& x, owned<T>&& y) { return std::move(x) + std::as_const(y); }
template <class T> owned<T> operator*(T const& s, owned<T> const& y) { return eager::operator*(s, y); }
} // namespace reuse

// (d) borrowing lazy expressions (references to the operands).
namespace borrowing {
template <class T> struct leaf {
    owned<T> const& a;
    T const& operator[](std::size_t i) const { return a[i]; }
};
template <class T> struct scalar {
    T s;
    T const& operator[](std::size_t) const { return s; }
};
template <class L, class R> struct sum {
    L l;
    R r;
    auto operator[](std::size_t i) const { return l[i] + r[i]; }
};
template <class L, class R> struct product {
    L l;
    R r;
    auto operator[](std::size_t i) const { return l[i] * r[i]; }
};
template <class T> leaf<T> wrap(owned<T> const& a) { return {a}; }
template <class E>
    requires(!std::is_lvalue_reference_v<E>)
E wrap(E&& e) { return std::move(e); }
template <class X> concept operand = requires(X const& x) { x[std::size_t{}]; };
template <operand L, operand R> auto operator+(L&& l, R&& r) {
    return sum<decltype(wrap(std::forward<L>(l))), decltype(wrap(std::forward<R>(r)))>{wrap(std::forward<L>(l)),
                                                                                         wrap(std::forward<R>(r))};
}
template <class T, operand R> auto operator*(T const& s, R&& r) {
    return product<scalar<T>, decltype(wrap(std::forward<R>(r)))>{{s}, wrap(std::forward<R>(r))};
}
// x = e: one loop. Every operand is read at the position written (no other aliasing here).
template <class T, class E> void assign(owned<T>& x, E const& e) {
    T* p = x.data();
    for (std::size_t i = 0; i < x.size(); ++i) p[i] = e[i];
}
} // namespace borrowing

// (c) owning lazy expressions over copy-on-write arrays.
namespace owning {
template <class T> class shared {
    struct block {
        std::atomic<std::size_t> count;
        std::size_t n;
        T* data;
    };

public:
    explicit shared(std::size_t n) : b_(new block{{1}, n, new T[n]()}) {}
    // A copy shares the storage; both handles then know that they may share it.
    shared(shared const& o) noexcept : b_(o.b_), may_share_(true) {
        o.may_share_ = true;
        if (b_) b_->count.fetch_add(1, std::memory_order_relaxed);
    }
    shared(shared&& o) noexcept : b_(std::exchange(o.b_, nullptr)), may_share_(o.may_share_) {}
    shared& operator=(shared o) noexcept {
        std::swap(b_, o.b_);
        std::swap(may_share_, o.may_share_);
        return *this;
    }
    ~shared() { release(); }
    std::size_t size() const { return b_->n; }
    T const& operator[](std::size_t i) const { return b_->data[i]; }
    // A write first makes the storage unique (copy on write). The handle's own flag is tested
    // first: a plain load the compiler can hoist out of a loop, unlike the atomic count.
    T& operator[](std::size_t i) {
        if (may_share_) unshare();
        return b_->data[i];
    }
    // The same, testing the atomic count at every write.
    T& write_counted(std::size_t i) {
        unshare();
        return b_->data[i];
    }
    T const* data() const { return b_->data; }
    T* data() {
        unshare();
        return b_->data;
    }
    T const* storage() const { return b_ ? b_->data : nullptr; }
    std::size_t references() const { return b_->count.load(std::memory_order_acquire); }
    // The storage for an assignment of an expression `references` of whose shares are its own
    // operands, read at the positions written: no copy is needed then.
    T* data_for_assignment(std::size_t shares_in_expression) {
        if (references() != 1 + shares_in_expression) unshare();
        return b_->data;
    }

private:
    void unshare() {
        if (b_->count.load(std::memory_order_acquire) == 1) {
            may_share_ = false;
            return;
        }
        shared copy(b_->n);
        std::copy(b_->data, b_->data + b_->n, copy.b_->data);
        *this = std::move(copy);
    }
    void release() noexcept {
        if (b_ && b_->count.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            delete[] b_->data;
            delete b_;
        }
    }
    block* b_;
    mutable bool may_share_ = false;
};

// Each node owns its operands (arrays by shared storage, sub-expressions by value) and has the
// cache a named expression evaluates into at its first use (empty here: assigned at once).
// A leaf keeps the storage alive and reads it through a pointer taken once: the storage cannot
// change while it is shared (a writer copies it first).
template <class T> struct leaf {
    shared<T> a;
    T const* p;
    T const& operator[](std::size_t i) const { return p[i]; }
    std::size_t shares(T const* s) const { return p == s; }
};
template <class T> struct scalar {
    T s;
    T const& operator[](std::size_t) const { return s; }
    std::size_t shares(T const*) const { return 0; }
};
template <class L, class R, class T> struct sum {
    L l;
    R r;
    T* cache = nullptr;
    auto operator[](std::size_t i) const { return l[i] + r[i]; }
    std::size_t shares(T const* s) const { return l.shares(s) + r.shares(s); }
};
template <class L, class R, class T> struct product {
    L l;
    R r;
    T* cache = nullptr;
    auto operator[](std::size_t i) const { return l[i] * r[i]; }
    std::size_t shares(T const* s) const { return l.shares(s) + r.shares(s); }
};
template <class T> leaf<T> wrap(shared<T> const& a) { return {a, a.storage()}; }
template <class E>
    requires(!std::is_lvalue_reference_v<E>)
E wrap(E&& e) { return std::move(e); }
template <class X> struct value_of;
template <class T> struct value_of<shared<T>> {
    using type = T;
};
template <class T> struct value_of<leaf<T>> {
    using type = T;
};
template <class L, class R, class T> struct value_of<sum<L, R, T>> {
    using type = T;
};
template <class L, class R, class T> struct value_of<product<L, R, T>> {
    using type = T;
};
template <class X> using value_t = typename value_of<std::remove_cvref_t<X>>::type;
template <class X> concept operand = requires(X const& x) { x[std::size_t{}]; };
template <operand L, operand R> auto operator+(L&& l, R&& r) {
    return sum<decltype(wrap(std::forward<L>(l))), decltype(wrap(std::forward<R>(r))), value_t<L>>{
        wrap(std::forward<L>(l)), wrap(std::forward<R>(r))};
}
template <class T, operand R> auto operator*(T const& s, R&& r) {
    return product<scalar<T>, decltype(wrap(std::forward<R>(r))), T>{{s}, wrap(std::forward<R>(r))};
}
template <class T, class E> void assign(shared<T>& x, E const& e) {
    T* p = x.data_for_assignment(e.shares(x.storage()));
    for (std::size_t i = 0; i < x.size(); ++i) p[i] = e[i];
}
} // namespace owning

// --- Values and timing ----------------------------------------------------------------------------

template <class T> T value(std::size_t i, std::size_t k) {
    if constexpr (std::is_same_v<T, double>)
        return static_cast<double>((i * 7 + k * 13) % 101) / 17.0;
    else
        return T(lever::integer(static_cast<long>((i * 7 + k * 13) % 101)), lever::integer(static_cast<long>(1 + k)));
}

struct measure {
    double ns_per_element;
    double allocations_per_statement;
};

// Runs `statement` `repeat` times, three rounds, keeps the fastest round.
template <class F> measure run(std::size_t n, std::size_t repeat, F&& statement) {
    double best = 1e300;
    std::size_t allocated = 0;
    for (int round = 0; round < 3; ++round) {
        std::size_t const before = allocations;
        auto const start = std::chrono::steady_clock::now();
        for (std::size_t k = 0; k < repeat; ++k) statement();
        auto const stop = std::chrono::steady_clock::now();
        allocated = allocations - before;
        best = std::min(best, std::chrono::duration<double, std::nano>(stop - start).count());
    }
    return {best / static_cast<double>(repeat * n), static_cast<double>(allocated) / static_cast<double>(repeat)};
}

volatile double sink;

template <class T> double probe(T const& x) {
    if constexpr (std::is_same_v<T, double>)
        return x;
    else
        return static_cast<double>(x);
}

template <class T> void kernels(std::size_t n, std::size_t repeat) {
    owned<T> a(n), b(n), c(n), y(n), r(n), x(n);
    owning::shared<T> sa(n), sb(n), sc(n), sy(n), sr(n), sx(n);
    for (std::size_t i = 0; i < n; ++i) {
        a[i] = sa[i] = value<T>(i, 1);
        b[i] = sb[i] = value<T>(i, 2);
        c[i] = sc[i] = value<T>(i, 3);
        y[i] = sy[i] = value<T>(i, 4);
        x[i] = sx[i] = value<T>(i, 5);
    }
    using array = lever::mdarray<T, lever::dims<1>>;
    array la(n), lb(n), lc(n), ly(n), lr(n), lx(n);
    for (std::size_t i = 0; i < n; ++i) {
        la[i] = a[i];
        lb[i] = b[i];
        lc[i] = c[i];
        ly[i] = y[i];
        lx[i] = x[i];
    }
    T const s = value<T>(3, 6);
    // x = x + s * y runs on doubles only (rationals would grow at every repetition).
    auto print = [&](char const* kernel, char const* form, measure m) {
        std::printf("%-12s %-10s %10zu %10.3f %8.2f\n", kernel, form, n, m.ns_per_element, m.allocations_per_statement);
    };

    print("a+b+c", "hand", run(n, repeat, [&] {
              T* p = r.data();
              for (std::size_t i = 0; i < n; ++i) p[i] = a[i] + b[i] + c[i];
              sink = probe(r[n / 2]);
          }));
    print("a+b+c", "eager", run(n, repeat, [&] {
              using namespace eager;
              r = a + b + c;
              sink = probe(r[n / 2]);
          }));
    print("a+b+c", "reuse", run(n, repeat, [&] {
              using namespace reuse;
              r = a + b + c;
              sink = probe(r[n / 2]);
          }));
    print("a+b+c", "owning", run(n, repeat, [&] {
              using namespace owning;
              assign(sr, sa + sb + sc);
              sink = probe(std::as_const(sr)[n / 2]);
          }));
    print("a+b+c", "borrowing", run(n, repeat, [&] {
              using namespace borrowing;
              assign(r, a + b + c);
              sink = probe(r[n / 2]);
          }));
    print("a+b+c", "lever", run(n, repeat, [&] {
              lr = la + lb + lc;
              sink = probe(lr[n / 2]);
          }));

    // x = x + s * y: the result is also an operand, read at the position written.
    if constexpr (std::is_same_v<T, double>) {
        print("x+s*y", "hand", run(n, repeat, [&] {
                  T* p = x.data();
                  for (std::size_t i = 0; i < n; ++i) p[i] = p[i] + s * y[i];
                  sink = probe(x[n / 2]);
              }));
        print("x+s*y", "eager", run(n, repeat, [&] {
                  using namespace eager;
                  x = x + s * y;
                  sink = probe(x[n / 2]);
              }));
        print("x+s*y", "reuse", run(n, repeat, [&] {
                  using namespace reuse;
                  x = x + s * y;
                  sink = probe(x[n / 2]);
              }));
        print("x+s*y", "owning", run(n, repeat, [&] {
                  using namespace owning;
                  assign(sx, sx + s * sy);
                  sink = probe(std::as_const(sx)[n / 2]);
              }));
        print("x+s*y", "borrowing", run(n, repeat, [&] {
                  using namespace borrowing;
                  assign(x, x + s * y);
                  sink = probe(x[n / 2]);
              }));
        print("x+s*y", "lever", run(n, repeat, [&] {
                  lx = lx + s * ly;
                  sink = probe(lx[n / 2]);
              }));
    }

    // Writing every element through operator[] (no expression): unique against copy on write.
    print("r[i]=a[i]", "unique", run(n, repeat, [&] {
              for (std::size_t i = 0; i < n; ++i) r[i] = a[i];
              sink = probe(r[n / 2]);
          }));
    print("r[i]=a[i]", "lever", run(n, repeat, [&] {
              for (std::size_t i = 0; i < n; ++i) lr[i] = std::as_const(la)[i];
              sink = probe(lr[n / 2]);
          }));
    print("r[i]=a[i]", "cow-count", run(n, repeat, [&] {
              for (std::size_t i = 0; i < n; ++i) sr.write_counted(i) = std::as_const(sa)[i];
              sink = probe(std::as_const(sr)[n / 2]);
          }));
    print("r[i]=a[i]", "cow-flag", run(n, repeat, [&] {
              for (std::size_t i = 0; i < n; ++i) sr[i] = std::as_const(sa)[i];
              sink = probe(std::as_const(sr)[n / 2]);
          }));
}

} // namespace bench

int main(int argc, char** argv) {
    bool const rational = argc > 1 && std::strcmp(argv[1], "rational") == 0;
    std::size_t const last = argc > 2 ? std::strtoull(argv[2], nullptr, 10) : (rational ? 1000000 : 10000000);
    std::printf("%-12s %-10s %10s %10s %8s\n", "kernel", "form", "n", "ns/elt", "allocs");
    for (std::size_t n = 1000; n <= last; n *= 10) {
        std::size_t const work = rational ? 2000000 : 200000000;
        std::size_t const repeat = std::max<std::size_t>(1, work / n);
        if (rational)
            bench::kernels<lever::rational>(n, repeat);
        else
            bench::kernels<double>(n, repeat);
    }
}
