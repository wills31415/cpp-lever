// Elementwise operations on whole arrays (design/decisions.md S19):
//
//     lever::mdarray c = a * b + 1;        // one loop, no temporary array
//     c = 2 * c - a / 3;                   // in place: c is read only at the positions written
//     c += a;                              // c = c + a
//     auto f = lever::vectorize([](double x, double y) { return x < y ? x : y; });
//     c = f(a, b);                         // any function, elementwise
//
// Operands: arrays (`lever::mdarray`), views (`lever::mdarray_view`) and expressions of the same
// rank, and scalars, applied at every position. Static extents that differ are refused at compile
// time; dynamic ones that differ throw `lever::shape_mismatch` (the result does not exist, charter
// §4.4 case 3; one comparison per dimension).
//
// Lazy, used where written: `a * b + 1` is an expression, computed in one fused loop by the
// array that receives it (`lever::mdarray c = …`, `c = …`) or by a reduction (`lever::sum(a * b)`);
// measured at the speed of the hand-written loop, without allocation (S19). An expression holds
// references to the arrays it reads, valid until the end of the statement, so a named expression
// is refused at compile time: `auto e = a + b;` compiles, but every use of `e` is refused with a
// message naming the rule; name the array instead, `lever::mdarray c = a + b;`. A temporary array
// operand (`f() + a`) is moved into the expression, which owns it. std::move(e) remains an
// explicit escape, valid while the arrays that e reads live.
#pragma once

#include <lever/core/contract.hpp>
#include <lever/mdarray/detail/base.hpp>
#include <lever/mdarray/extents.hpp>
#include <lever/mdarray/layout.hpp>
#include <lever/mdarray/mdarray.hpp>
#include <lever/mdarray/view.hpp>

#include <cstddef>
#include <cstdint>
#include <type_traits>

// The iterations of the fused loop are independent in memory: every operand either does not
// overlap the result or is read exactly at the position written (checked before, reads_elsewhere).
// Without the hint, the compiler tests the overlap of y read and y written in y = a * x + y, the
// test fails and the loop stays scalar (measured: 2 times slower, S19).
#if defined(__clang__)
#    define LEVER_MDARRAY_INDEPENDENT_LOOP _Pragma("clang loop vectorize(assume_safety)")
#elif defined(__GNUC__)
#    define LEVER_MDARRAY_INDEPENDENT_LOOP _Pragma("GCC ivdep")
#elif defined(_MSC_VER)
#    define LEVER_MDARRAY_INDEPENDENT_LOOP __pragma(loop(ivdep))
#else
#    define LEVER_MDARRAY_INDEPENDENT_LOOP
#endif

// The hint asks Clang for vectorization, and Clang warns where it is impossible (elements that are
// not machine numbers): expected.
#if defined(__clang__)
#    pragma clang diagnostic push
#    pragma clang diagnostic ignored "-Wpass-failed"
#endif

namespace lever {

namespace detail::md {

template <class T>
concept array_like = is_mdarray<std::remove_cvref_t<T>> || is_view<std::remove_cvref_t<T>>;

// An expression given as an rvalue (a temporary, or std::move of a named one).
template <class T>
concept unnamed_expression = expression<T> && !std::is_lvalue_reference_v<T>;

// A named expression: refused as an operand (S19).
template <class T>
concept named_expression = expression<T> && std::is_lvalue_reference_v<T>;

template <class T>
concept array_operand = array_like<T> || unnamed_expression<T>;

// Anything else is a scalar, applied at every position (whether the operation exists on the
// elements is checked separately).
template <class T>
concept scalar_operand = !array_like<T> && !expression<T> && !is_extents<std::remove_cvref_t<T>> && !indexed<T> && !axis_like<T>;

template <class T>
concept operand = array_operand<T> || scalar_operand<T>;

// The elements an operand contributes: its elements, or the scalar itself.
template <class T>
struct element_of {
    using type = std::remove_cvref_t<T>;
};
template <class T>
    requires(array_like<T> || expression<T>)
struct element_of<T> {
    using type = typename std::remove_cvref_t<T>::value_type;
};
template <class T>
using element_t = typename element_of<T>::type;

// The extents of an operand, void for a scalar.
template <class T>
struct extents_of {
    using type = void;
};
template <class T>
    requires(array_like<T> || expression<T>)
struct extents_of<T> {
    using type = typename std::remove_cvref_t<T>::extents_type;
};

// Two extents types of one rank whose static extents agree; void (a scalar) agrees with any.
template <class E1, class E2>
constexpr bool static_extents_agree() noexcept {
    if constexpr (std::is_void_v<E1> || std::is_void_v<E2>) {
        return true;
    } else if constexpr (E1::rank() != E2::rank()) {
        return false;
    } else {
        for (std::size_t r = 0; r < E1::rank(); ++r) {
            std::size_t const a = E1::static_extent(r);
            std::size_t const b = E2::static_extent(r);
            if (a != dynamic_extent && b != dynamic_extent && a != b) return false;
        }
        return true;
    }
}

template <class A, class... T>
constexpr bool agrees_with_each() noexcept {
    return (static_extents_agree<typename extents_of<A>::type, typename extents_of<T>::type>() && ...);
}

template <class... T>
concept shapes_agree = (agrees_with_each<T, T...>() && ...);

// The extents of a result: a static extent wins over a dynamic one; void for scalars only.
template <class E1, class E2>
struct join_extents;
template <class E2>
struct join_extents<void, E2> {
    using type = E2;
};
template <class E1>
    requires(!std::is_void_v<E1>)
struct join_extents<E1, void> {
    using type = E1;
};
template <class I1, std::size_t... A, class I2, std::size_t... B>
struct join_extents<lever::extents<I1, A...>, lever::extents<I2, B...>> {
    using type = lever::extents<std::common_type_t<I1, I2>, (A != dynamic_extent ? A : B)...>;
};

// The extents of a node, from those of its leaves (void for a scalar leaf).
template <class... Leaves>
struct joined_extents {
    using type = void;
};
template <class First, class... Rest>
struct joined_extents<First, Rest...> {
    using type = typename join_extents<typename First::extents_type, typename joined_extents<Rest...>::type>::type;
};

// A position of other extents (the same rank), in the index type of To.
template <class To, class From>
constexpr decltype(auto) as_position(From const& p) noexcept {
    if constexpr (std::is_same_v<To, From>) {
        return (p);
    } else {
        To q{};
        for (std::size_t r = 0; r < sizeof(p.values) / sizeof(p.values[0]); ++r)
            q.values[r] = static_cast<std::remove_cvref_t<decltype(q.values[0])>>(p.values[r]);
        return q;
    }
}

// [first, first + span) and [out, out + span_out) overlap, and the operand is not read exactly at
// the positions written (the same place and the same mapping). Unordered pointers cannot be
// compared during constant evaluation: there, any other storage counts as overlapping.
template <class View, class T, class Mapping>
constexpr bool view_reads_elsewhere(View const& v, T const* out, Mapping const& m) noexcept {
    if constexpr (std::is_same_v<typename View::mapping_type, Mapping>) {
        if (static_cast<void const*>(v.data_handle()) == static_cast<void const*>(out) && v.mapping() == m) return false;
    }
    if (v.size() == 0 || m.extents().size() == 0) return false;
    if (std::is_constant_evaluated()) return true;
    auto const lo = reinterpret_cast<std::uintptr_t>(v.data_handle());
    auto const hi = lo + static_cast<std::uintptr_t>(v.mapping().required_span_size()) * sizeof(*v.data_handle());
    auto const out_lo = reinterpret_cast<std::uintptr_t>(out);
    auto const out_hi = out_lo + static_cast<std::uintptr_t>(m.required_span_size()) * sizeof(T);
    return lo < out_hi && out_lo < hi;
}

// --- Leaves --------------------------------------------------------------------------------------

// An array or a view the expression reads (borrowed: it outlives the statement).
template <class View>
struct view_leaf {
    using extents_type = typename View::extents_type;
    using value_type = typename View::value_type;

    View view;

    constexpr extents_type const& extents() const noexcept { return view.extents(); }
    template <class P>
    constexpr decltype(auto) at(P const& p) const {
        return view.at_position(as_position<position<extents_type>>(p));
    }
    constexpr decltype(auto) flat(std::size_t k) const { return view.data_handle()[k]; }
    template <class Layout>
    static constexpr bool flat_for =
        std::is_same_v<typename View::layout_type, Layout> &&
        (std::is_same_v<Layout, layout_right> || std::is_same_v<Layout, layout_left>);
    template <class T, class Mapping>
    constexpr bool reads_elsewhere(T const* out, Mapping const& m) const noexcept {
        return view_reads_elsewhere(view, out, m);
    }
};

// A temporary array, moved into the expression, which owns it: never the result's storage.
template <class Array>
struct owned_leaf {
    using extents_type = typename Array::extents_type;
    using value_type = typename Array::value_type;

    Array array;

    constexpr extents_type const& extents() const noexcept { return array.extents(); }
    template <class P>
    constexpr decltype(auto) at(P const& p) const {
        return array.data()[array.mapping().offset(as_position<position<extents_type>>(p))];
    }
    constexpr decltype(auto) flat(std::size_t k) const { return array.data()[k]; }
    template <class Layout>
    static constexpr bool flat_for = std::is_same_v<typename Array::layout_type, Layout>;
    template <class T, class Mapping>
    constexpr bool reads_elsewhere(T const*, Mapping const&) const noexcept {
        return false;
    }
};

template <class T>
struct scalar_leaf {
    using extents_type = void;
    using value_type = T;

    T value;

    template <class P>
    constexpr T const& at(P const&) const noexcept {
        return value;
    }
    constexpr T const& flat(std::size_t) const noexcept { return value; }
    template <class Layout>
    static constexpr bool flat_for = true;
    template <class U, class Mapping>
    constexpr bool reads_elsewhere(U const*, Mapping const&) const noexcept {
        return false;
    }
};

template <class T>
constexpr auto make_operand(T&& t) {
    using U = std::remove_cvref_t<T>;
    if constexpr (expression<U>) {
        return U(md::move(t));
    } else if constexpr (is_mdarray<U> && !std::is_lvalue_reference_v<T>) {
        return owned_leaf<U>{md::move(t)};
    } else if constexpr (is_mdarray<U>) {
        return view_leaf<typename U::const_view_type>{t.view()};
    } else if constexpr (is_view<U>) {
        using view_alias = mdarray_view<typename U::element_type const, typename U::extents_type, typename U::layout_type>;
        return view_leaf<view_alias>{view_alias(t)};
    } else {
        return scalar_leaf<U>{t};
    }
}

template <class T>
using operand_t = decltype(make_operand(declval<T>()));

// The operands of a node, in order (a minimal tuple: <tuple> is not needed).
template <class... T>
struct operands;
template <>
struct operands<> {
    template <class F, class... X>
    constexpr decltype(auto) apply(F&& f, X const&... x) const {
        return f(x...);
    }
};
template <class H, class... T>
struct operands<H, T...> {
    H head;
    operands<T...> tail;
    constexpr explicit operands(H&& h, T&&... t) : head(md::move(h)), tail(md::move(t)...) {}
    template <class F, class... X>
    constexpr decltype(auto) apply(F&& f, X const&... x) const {
        return tail.apply(f, x..., head);
    }
};

template <class Leaf>
inline constexpr bool is_scalar_leaf = std::is_void_v<typename Leaf::extents_type>;

// --- The elementwise node ------------------------------------------------------------------------

template <class Op, class... Leaves>
class elementwise : public mdops::operand, public expression_tag {
public:
    using extents_type = typename joined_extents<Leaves...>::type;
    using index_type = typename extents_type::index_type;
    using rank_type = std::size_t;
    using value_type = std::remove_cvref_t<decltype(declval<Op const&>()(
        declval<decltype(declval<Leaves const&>().flat(std::size_t{})) const&>()...))>;

    static constexpr rank_type rank() noexcept { return extents_type::rank(); }

    // The shapes of the array operands must be equal (lever::shape_mismatch otherwise).
    constexpr elementwise(Op op, Leaves&&... leaves) : op_(md::move(op)), operands_(md::move(leaves)...) {
        index_type values[rank() == 0 ? 1 : rank()]{};
        bool first = true;
        operands_.apply([&](auto const&... leaf) {
            (
                [&](auto const& l) {
                    if constexpr (!is_scalar_leaf<std::remove_cvref_t<decltype(l)>>) {
                        for (rank_type r = 0; r < rank(); ++r) {
                            auto const n = static_cast<index_type>(l.extents().extent_unchecked(r));
                            if (first) {
                                values[r] = n;
                            } else if (n != values[r]) {
                                throw shape_mismatch();
                            }
                        }
                        first = false;
                    }
                }(leaf),
                ...);
            return 0;
        });
        if constexpr (rank() > 0) {
            extents_ = extents_type(values);
        }
    }

    elementwise(elementwise const&) = delete;
    elementwise& operator=(elementwise const&) = delete;
    elementwise& operator=(elementwise&&) = delete;
    constexpr elementwise(elementwise&&) = default;
    constexpr ~elementwise() = default;

    constexpr extents_type const& extents() const noexcept { return extents_; }

    // The value at a position of the index set.
    template <class P>
    constexpr value_type at(P const& p) const {
        return operands_.apply([&](auto const&... leaf) { return op_(leaf.at(p)...); });
    }

    // The k-th value in the order of the storage, when every operand has the layout of the result.
    constexpr value_type flat(std::size_t k) const {
        return operands_.apply([&](auto const&... leaf) { return op_(leaf.flat(k)...); });
    }
    template <class Layout>
    static constexpr bool flat_for = (Leaves::template flat_for<Layout> && ...);

    // Some operand reads the storage [out, out + m.required_span_size()) at other positions than
    // those written (aliasing, charter §2.1).
    template <class T, class Mapping>
    constexpr bool reads_elsewhere(T const* out, Mapping const& m) const noexcept {
        return operands_.apply([&](auto const&... leaf) { return (leaf.reads_elsewhere(out, m) || ...); });
    }

    // out[m(i)] = the value at i, for every position i, in one loop (the caller has checked the
    // shapes and the aliasing).
    template <class T, class Mapping>
    constexpr void evaluate_into(T* out, Mapping const& m) const {
        if constexpr (flat_for<typename Mapping::layout_type>) {
            std::size_t const n = static_cast<std::size_t>(extents_.size());
            LEVER_MDARRAY_INDEPENDENT_LOOP
            for (std::size_t k = 0; k < n; ++k) out[k] = static_cast<T>(flat(k));
        } else {
            for_each_position(m.extents(), [&](position<typename Mapping::extents_type> const& p) {
                out[m.offset(p)] = static_cast<T>(at(p));
            });
        }
    }

private:
    Op op_;
    operands<Leaves...> operands_;
    extents_type extents_{};
};

template <class Op, class... T>
constexpr auto make_elementwise(Op op, T&&... t) {
    return elementwise<Op, operand_t<T>...>(md::move(op), make_operand(md::forward<T>(t))...);
}

// The operation exists on the elements.
template <class Op, class... T>
concept applies = requires(Op const& op, element_t<T> const&... e) { op(e...); };

// Operands of an elementwise operation: at least one array, no named expression, static
// extents that agree, and the operation defined on the elements.
template <class Op, class... T>
concept elementwise_operands =
    (operand<T> && ...) && (array_operand<T> || ...) && shapes_agree<T...> && applies<Op, T...>;

// The same operands with a named expression among them: refused, with the reason.
template <class... T>
concept refused_operands = (named_expression<T> || ...) && ((operand<T> || named_expression<T>) && ...);

// An integer operand of a floating-point operation, converted explicitly: the usual arithmetic
// conversion, the same value, without the warning of -Wconversion on every instantiation (a
// position i in 0.5 * i, an array of integers times a double).
template <class A, class B>
constexpr decltype(auto) promoted(A const& a) noexcept {
    if constexpr (std::is_integral_v<A> && std::is_floating_point_v<B>) {
        return static_cast<B>(a);
    } else {
        return (a);
    }
}

struct add_op {
    template <class A, class B>
    constexpr auto operator()(A const& a, B const& b) const -> decltype(a + b) {
        return promoted<A, B>(a) + promoted<B, A>(b);
    }
};
struct subtract_op {
    template <class A, class B>
    constexpr auto operator()(A const& a, B const& b) const -> decltype(a - b) {
        return promoted<A, B>(a) - promoted<B, A>(b);
    }
};
struct multiply_op {
    template <class A, class B>
    constexpr auto operator()(A const& a, B const& b) const -> decltype(a * b) {
        return promoted<A, B>(a) * promoted<B, A>(b);
    }
};
struct divide_op {
    template <class A, class B>
    constexpr auto operator()(A const& a, B const& b) const -> decltype(a / b) {
        return promoted<A, B>(a) / promoted<B, A>(b);
    }
};
struct negate_op {
    template <class A>
    constexpr auto operator()(A const& a) const -> decltype(-a) {
        return -a;
    }
};
struct identity_op {
    template <class A>
    constexpr auto operator()(A const& a) const -> decltype(+a) {
        return +a;
    }
};

template <class F>
struct call_op {
    F f;
    template <class... T>
    constexpr auto operator()(T const&... t) const -> decltype(f(t...)) {
        return f(t...);
    }
};

} // namespace detail::md

// --- Operators, found by argument-dependent lookup for arrays, views and expressions only ---------

namespace detail::mdops {

#define LEVER_MDARRAY_BINARY_OPERATOR(symbol, functor)                                                                 \
    template <class A, class B>                                                                                        \
        requires md::elementwise_operands<md::functor, A, B>                                                           \
    constexpr auto operator symbol(A&& a, B&& b) {                                                                     \
        return md::make_elementwise(md::functor{}, md::forward<A>(a), md::forward<B>(b));                              \
    }                                                                                                                  \
    template <class A, class B, class a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression = void> \
        requires md::refused_operands<A, B>                                                                            \
    auto operator symbol(A&&, B&&) = delete;

LEVER_MDARRAY_BINARY_OPERATOR(+, add_op)
LEVER_MDARRAY_BINARY_OPERATOR(-, subtract_op)
LEVER_MDARRAY_BINARY_OPERATOR(*, multiply_op)
LEVER_MDARRAY_BINARY_OPERATOR(/, divide_op)
#undef LEVER_MDARRAY_BINARY_OPERATOR

template <class A>
    requires md::elementwise_operands<md::negate_op, A>
constexpr auto operator-(A&& a) {
    return md::make_elementwise(md::negate_op{}, md::forward<A>(a));
}
template <class A>
    requires md::elementwise_operands<md::identity_op, A>
constexpr auto operator+(A&& a) {
    return md::make_elementwise(md::identity_op{}, md::forward<A>(a));
}
template <class A, class a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression = void>
    requires md::refused_operands<A>
auto operator-(A&&) = delete;
template <class A, class a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression = void>
    requires md::refused_operands<A>
auto operator+(A&&) = delete;

// a op= b is a = a op b: in place, b read at the positions written or copied first (aliasing).
#define LEVER_MDARRAY_COMPOUND(symbol, functor)                                                                        \
    template <class T, class E, class L, class B>                                                                      \
        requires md::elementwise_operands<md::functor, lever::mdarray<T, E, L> const&, B> &&                           \
                 std::is_assignable_v<lever::mdarray<T, E, L>&,                                                        \
                                      md::elementwise<md::functor, md::operand_t<lever::mdarray<T, E, L> const&>,      \
                                                      md::operand_t<B>>>                                               \
    constexpr lever::mdarray<T, E, L>& operator symbol##=(lever::mdarray<T, E, L>& a, B&& b) {                          \
        return a = md::make_elementwise(md::functor{}, static_cast<lever::mdarray<T, E, L> const&>(a),                 \
                                        md::forward<B>(b));                                                            \
    }                                                                                                                  \
    template <class T, class E, class L, class B,                                                                      \
              class a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression = void>                   \
        requires md::named_expression<B>                                                                               \
    lever::mdarray<T, E, L>& operator symbol##=(lever::mdarray<T, E, L>&, B&&) = delete;

LEVER_MDARRAY_COMPOUND(+, add_op)
LEVER_MDARRAY_COMPOUND(-, subtract_op)
LEVER_MDARRAY_COMPOUND(*, multiply_op)
LEVER_MDARRAY_COMPOUND(/, divide_op)
#undef LEVER_MDARRAY_COMPOUND

} // namespace detail::mdops

// --- Functions of the user, elementwise ------------------------------------------------------------

// vectorize(f)(x, y…): f at every position when an argument is an array or an expression (the
// others are scalars, the same everywhere), a plain call of f otherwise. The guarantee of the
// result is f's.
template <class F>
class vectorized {
public:
    constexpr explicit vectorized(F f) : f_(detail::md::move(f)) {}

    template <class... T>
        requires detail::md::elementwise_operands<detail::md::call_op<F>, T...>
    constexpr auto operator()(T&&... t) const {
        return detail::md::make_elementwise(detail::md::call_op<F>{f_}, detail::md::forward<T>(t)...);
    }

    // In the index notation (<lever/mdarray/indexed.hpp>): F(x[i], x[j]), an expression whose
    // arguments are scopes of their own (guard 2).
    template <class... T>
        requires((detail::md::indexed<T> || ...) || (detail::md::axis_like<T> || ...))
    constexpr auto operator()(T&&... t) const {
        return detail::md::make_function_node(f_, detail::md::forward<T>(t)...);
    }

    template <class... T>
        requires(!(detail::md::array_like<T> || ...) && !(detail::md::expression<T> || ...) &&
                 !(detail::md::indexed<T> || ...) && !(detail::md::axis_like<T> || ...) &&
                 requires(F const& f, T&&... t) { f(detail::md::forward<T>(t)...); })
    constexpr decltype(auto) operator()(T&&... t) const {
        return f_(detail::md::forward<T>(t)...);
    }

    template <class... T>
        requires detail::md::refused_operands<T...>
    void operator()(T&&...) const = delete;

private:
    F f_;
};

template <class F>
constexpr vectorized<std::decay_t<F>> vectorize(F&& f) {
    return vectorized<std::decay_t<F>>(detail::md::forward<F>(f));
}

} // namespace lever

#if defined(__clang__)
#    pragma clang diagnostic pop
#endif
