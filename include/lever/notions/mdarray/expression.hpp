// Elementwise operations on whole arrays (design/decisions.md S19):
//
//     lever::mdarray c = a * b + 1;        // one loop, no temporary array
//     c = 2 * c - a / 3;                   // in place: c is read only at the positions written
//     c += a;                              // c = c + a
//     auto f = lever::vectorize([](double x, double y) { return x < y ? x : y; });
//     c = f(a, b);                         // any function, elementwise
//
// Comparisons `<`, `<=`, `>`, `>=` give a mask, combined by `&&`, `||`, `!` (design/decisions.md
// S22; `==` stays the equality of two arrays, a bool; <lever/notions/mdarray/mask.hpp> has the rest). An
// unnamed expression enters the index notation as an array does: `(a + b)[i, j]`.
//
// Operands: arrays (`lever::mdarray`), views (`lever::mdarray_view`) and expressions of the same
// rank, and scalars, applied at every position. Static extents that differ are refused at compile
// time; dynamic ones that differ throw `lever::shape_mismatch` (the result does not exist, charter
// §4.4 case 3; one comparison per dimension).
//
// Lazy, used where written: `a * b + 1` is an expression, computed in one fused loop by the
// array that receives it (`lever::mdarray c = …`, `c = …`) or by a reduction (`lever::sum(a * b)`);
// measured at the speed of the hand-written loop, without allocation (S19). An expression borrows
// the arrays it reads and owns the temporaries (`f() + a`: moved into it). Named (S26),
// `auto e = a + b;` is an expression, evaluated at each use with the values of that moment, an
// operand like a named array (borrowed by the expressions that use it), copied with what it holds;
// `lever::mdarray c = a + b;` is the value. An expression must not outlive the arrays it borrows.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/lifetimebound.hpp>
#include <lever/notions/mdarray/detail/base.hpp>
#include <lever/notions/mdarray/detail/indexed_fwd.hpp>
#include <lever/notions/mdarray/extents.hpp>
#include <lever/notions/mdarray/layout.hpp>
#include <lever/notions/mdarray/mdarray.hpp>
#include <lever/notions/mdarray/view.hpp>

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

// An expression given as an rvalue (a temporary, or std::move of a named one): moved into the
// expressions that use it.
template <class T>
concept unnamed_expression = expression<T> && !std::is_lvalue_reference_v<T>;

// A named expression (`auto e = a + b;`, design/decisions.md S26): an operand like a named array,
// borrowed by the expressions that use it, and evaluated at each use with the values of that moment.
template <class T>
concept named_expression = expression<T> && std::is_lvalue_reference_v<T>;

template <class T>
concept array_operand = array_like<T> || expression<T>;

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
    // Some element read lies in [lo, hi) (the index notation, which has no mapping to compare).
    constexpr bool overlaps(void const* lo, void const* hi) const noexcept {
        if (view.size() == 0 || lo == hi) return false;
        if (std::is_constant_evaluated()) return true;
        auto const first = reinterpret_cast<std::uintptr_t>(view.data_handle());
        auto const last = first + static_cast<std::uintptr_t>(view.mapping().required_span_size()) * sizeof(*view.data_handle());
        return first < reinterpret_cast<std::uintptr_t>(hi) && reinterpret_cast<std::uintptr_t>(lo) < last;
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
    constexpr bool overlaps(void const*, void const*) const noexcept { return false; }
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
    constexpr bool overlaps(void const*, void const*) const noexcept { return false; }
};

// A named expression, borrowed: the leaf reads it where it stands (it must outlive its users, as a
// named array does).
template <class Expression>
struct expression_ref {
    using extents_type = typename Expression::extents_type;
    using value_type = typename Expression::value_type;

    Expression const* expression;

    constexpr extents_type const& extents() const noexcept { return expression->extents(); }
    template <class P>
    constexpr decltype(auto) at(P const& p) const {
        return expression->at(p);
    }
    constexpr decltype(auto) flat(std::size_t k) const { return expression->flat(k); }
    template <class Layout>
    static constexpr bool flat_for = Expression::template flat_for<Layout>;

    // Common subexpressions (S37): a named expression used twice in a statement is computed once.
    template <class W, class Ctx>
        requires requires(Expression const& e, W const& w, Ctx& ctx) { e.read(w, ctx); }
    constexpr value_type read(W const& w, Ctx& ctx) const {
        if constexpr (Ctx::template holds<expression_ref>) {
            auto& slot = ctx.template slot<expression_ref>();
            if (slot.active) {
                if (!slot.filled) {
                    slot.value = expression->read(w, ctx);
                    slot.filled = true;
                }
                return slot.value;
            }
        }
        return expression->read(w, ctx);
    }
    template <class F>
        requires requires(Expression const& e, F& f) { e.visit(f); }
    constexpr void visit(F& f) const {
        f(*this);
        expression->visit(f);
    }
    template <class T, class Mapping>
    constexpr bool reads_elsewhere(T const* out, Mapping const& m) const noexcept {
        return expression->reads_elsewhere(out, m);
    }
    constexpr bool overlaps(void const* lo, void const* hi) const noexcept { return expression->overlaps(lo, hi); }
};

// An operand the expression borrows: a named array or expression (an lvalue). A view is a handle,
// copied into the expression: the array it views is borrowed, not the view.
template <class T>
concept held = std::is_lvalue_reference_v<T> && (is_mdarray<std::remove_cvref_t<T>> || expression<std::remove_cvref_t<T>>);

template <class T>
constexpr auto make_operand(T&& t) {
    using U = std::remove_cvref_t<T>;
    if constexpr (expression<U> && std::is_lvalue_reference_v<T>) {
        return expression_ref<U>{&t};
    } else if constexpr (expression<U>) {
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

template <class F>
struct call_op;

// Whether an expression calls a function (lever::vectorize, the functions of elementary and special
// on arrays) somewhere in its tree. Such a loop gets no forced vectorization: Clang 23 reports one it
// cannot do (-Wpass-failed, an error under -Werror) when the function is not inlined into vector code.
template <class T>
struct calls_a_function : std::false_type {};
template <class F>
struct calls_a_function<call_op<F>> : std::true_type {};
template <template <class...> class Template, class... A>
struct calls_a_function<Template<A...>> : std::bool_constant<(calls_a_function<A>::value || ...)> {};
template <class T>
inline constexpr bool calls_a_function_v = calls_a_function<std::remove_cvref_t<T>>::value;

// --- Common subexpressions (design/decisions.md S37) ---------------------------------------------
//
// A subexpression that calls a costly pure function and occurs several times in a statement, reading
// the same values (lever::exp(x) * lever::exp(x), e * e for a named e), is computed once per element.
// Decided once per statement, never per element; only for trees that call a function (cheap
// operations are merged by the compilers, and a test per element would keep the loop from being
// vectorized: S33).

// A function of the library marks itself pure (using lever_pure = void): the same arguments give the
// same value, and nothing else happens. A function of the user is called at each occurrence, as
// written.
template <class F>
concept marked_pure = requires { typename F::lever_pure; };
template <class Op>
inline constexpr bool pure_op = true;
template <class F>
inline constexpr bool pure_op<call_op<F>> = marked_pure<F>;

template <class... T>
struct type_list {};
template <class... L>
struct concat_lists;
template <>
struct concat_lists<> {
    using type = type_list<>;
};
template <class... A>
struct concat_lists<type_list<A...>> {
    using type = type_list<A...>;
};
template <class... A, class... B, class... Rest>
struct concat_lists<type_list<A...>, type_list<B...>, Rest...> {
    using type = typename concat_lists<type_list<A..., B...>, Rest...>::type;
};

// Every subtree of a tree, as a list of types (with repetitions); specialized for the nodes below.
template <class T>
struct subtrees {
    using type = type_list<T>;
};
// Whether every operation of a tree is pure.
template <class T>
inline constexpr bool pure_tree = true;
// Whether a subtree is shared when it occurs twice: a node, pure, that calls a function.
template <class T>
inline constexpr bool shareable_node = false;

template <class T, class List>
inline constexpr std::size_t occurrences = 0;
template <class T, class... L>
inline constexpr std::size_t occurrences<T, type_list<L...>> = (std::size_t{std::is_same_v<T, L>} + ... + 0);

template <class Done, class Rest, class All>
struct shared_types_of;
template <class... D, class All>
struct shared_types_of<type_list<D...>, type_list<>, All> {
    using type = type_list<D...>;
};
template <class... D, class H, class... R, class All>
struct shared_types_of<type_list<D...>, type_list<H, R...>, All> {
    static constexpr bool take = shareable_node<H> && occurrences<H, All> >= 2 && !(std::is_same_v<H, D> || ...);
    using type = typename shared_types_of<std::conditional_t<take, type_list<D..., H>, type_list<D...>>, type_list<R...>,
                                          All>::type;
};
// The subtrees of Tree shared when their occurrences read the same values.
template <class Tree>
using shared_types = typename shared_types_of<type_list<>, typename subtrees<Tree>::type, typename subtrees<Tree>::type>::type;

// One value per shared subtree, for the element being computed.
template <class Node>
struct shared_slot {
    Node const* first = nullptr;
    bool active = true;
    bool filled = false;
    typename Node::value_type value{};
};
template <class List>
struct shared_context;
template <>
struct shared_context<type_list<>> {
    template <class N>
    static constexpr bool holds = false;
    constexpr void reset() noexcept {}
    constexpr bool any_active() const noexcept { return false; }
};
template <class H, class... T>
struct shared_context<type_list<H, T...>> : shared_context<type_list<T...>> {
    using base = shared_context<type_list<T...>>;
    shared_slot<H> here;
    template <class N>
    static constexpr bool holds = std::is_same_v<N, H> || (std::is_same_v<N, T> || ...);
    template <class N>
    constexpr shared_slot<N>& slot() noexcept {
        if constexpr (std::is_same_v<N, H>) {
            return here;
        } else {
            return base::template slot<N>();
        }
    }
    constexpr void reset() noexcept {
        here.filled = false;
        base::reset();
    }
    constexpr bool any_active() const noexcept { return (here.active && here.first != nullptr) || base::any_active(); }
};

// Where an element is read: its rank in the storage (flat), or its position.
struct flat_place {
    std::size_t k;
};
template <class Leaf, class W>
constexpr decltype(auto) read_leaf(Leaf const& leaf, W const& w) {
    if constexpr (std::is_same_v<W, flat_place>) {
        return leaf.flat(w.k);
    } else {
        return leaf.at(w);
    }
}
// A node reads through the context; a leaf directly.
template <class Leaf, class W, class Ctx>
constexpr decltype(auto) read_shared(Leaf const& leaf, W const& w, Ctx& ctx) {
    if constexpr (requires { leaf.read(w, ctx); }) {
        return leaf.read(w, ctx);
    } else {
        return read_leaf(leaf, w);
    }
}
template <class Leaf, class F>
constexpr void visit_nodes(Leaf const& leaf, F& f) {
    if constexpr (requires { leaf.visit(f); }) leaf.visit(f);
}

// Whether two leaves of one type read the same values: the same storage through the same mapping, the
// same scalar (a zero is not compared: −0 and +0 differ for some functions), the same named expression. Two
// temporaries are never compared (O(n)).
template <class View>
struct view_leaf;
template <class Array>
struct owned_leaf;
template <class T>
struct scalar_leaf;
template <class Expression>
struct expression_ref;
template <class Op>
constexpr bool same_op(Op const& a, Op const& b) {
    if constexpr (std::is_empty_v<Op>) {
        return true;
    } else if constexpr (requires { a.f; }) {
        return same_op(a.f, b.f);
    } else if constexpr (requires { bool(a == b); } && !std::is_floating_point_v<Op>) {
        return a == b;
    } else {
        return false;
    }
}
template <class View>
constexpr bool same_values(view_leaf<View> const& a, view_leaf<View> const& b) {
    return a.view.data_handle() == b.view.data_handle() && a.view.mapping() == b.view.mapping();
}
template <class Array>
constexpr bool same_values(owned_leaf<Array> const& a, owned_leaf<Array> const& b) {
    return &a == &b;
}
template <class T>
constexpr bool same_values(scalar_leaf<T> const& a, scalar_leaf<T> const& b) {
    if constexpr (std::is_floating_point_v<T>) {
        return a.value == b.value && a.value != T(0); // two zeros may differ in sign: not shared
    } else if constexpr (std::is_arithmetic_v<T>) {
        return a.value == b.value;
    } else {
        return false;
    }
}
template <class Expression>
constexpr bool same_values(expression_ref<Expression> const& a, expression_ref<Expression> const& b) {
    return a.expression == b.expression;
}
template <class Node>
    requires requires(Node const& n) { n.same_values_as(n); }
constexpr bool same_values(Node const& a, Node const& b) {
    return a.same_values_as(b);
}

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

    // A copy copies what the expression holds: borrowed arrays stay borrowed, owned temporaries are
    // copied (S26). No assignment: an expression is not rebound.
    constexpr elementwise(elementwise const&) = default;
    elementwise& operator=(elementwise const&) = delete;
    elementwise& operator=(elementwise&&) = delete;
    constexpr elementwise(elementwise&&) = default;
    constexpr ~elementwise() = default;

    constexpr extents_type const& extents() const noexcept { return extents_; }

    // An expression is not one truth value: `if (a < b)` is refused (S22); say which is meant,
    // lever::all(a < b), lever::any(a < b), or a == b for the equality of two arrays. (GCC prints the
    // parameter; Clang shows the line of the declaration, hence the comment on it.)
    template <class an_expression_is_not_one_truth_value_reduce_it_with_all_any_or_count = void>
    explicit operator bool() const = delete; // an expression is not one truth value: lever::all, any or count

    // The value at a position of the index set.
    template <class P>
    constexpr value_type at(P const& p) const {
        return operands_.apply([&](auto const&... leaf) { return op_(leaf.at(p)...); });
    }

    // Common subexpressions (S37): the value at w, a shared subtree computed once per element.
    template <class W, class Ctx>
    constexpr value_type read(W const& w, Ctx& ctx) const {
        if constexpr (Ctx::template holds<elementwise>) {
            auto& slot = ctx.template slot<elementwise>();
            if (slot.active) {
                if (!slot.filled) {
                    slot.value = compute(w, ctx);
                    slot.filled = true;
                }
                return slot.value;
            }
        }
        return compute(w, ctx);
    }
    template <class F>
    constexpr void visit(F& f) const {
        f(*this);
        operands_.apply([&](auto const&... leaf) {
            (visit_nodes(leaf, f), ...);
            return 0;
        });
    }
    constexpr bool same_values_as(elementwise const& other) const {
        if (!same_op(op_, other.op_)) return false;
        return operands_.apply([&](auto const&... mine) {
            return other.operands_.apply([&](auto const&... theirs) { return (same_values(mine, theirs) && ...); });
        });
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
    constexpr bool overlaps(void const* lo, void const* hi) const noexcept {
        return operands_.apply([&](auto const&... leaf) { return (leaf.overlaps(lo, hi) || ...); });
    }

    // The index notation on an expression (S22): (a + b)[i, j], read at the positions of the axes
    // (narrow contract: every integer lies in its dimension). Written there, the leaf owns the
    // expression; named, it borrows it.
    template <class... S>
        requires(sizeof...(S) == rank() && with_axes<S...>)
    constexpr auto operator[](S const&... slots) && {
        return make_expression_leaf(md::move(*this), slots...);
    }
    // A named expression indexed, e[i, j] (S26): borrowed, as a named array is.
    template <class... S>
        requires(sizeof...(S) == rank() && with_axes<S...>)
    constexpr auto operator[](S const&... slots) const& LEVER_LIFETIMEBOUND {
        return make_expression_leaf(expression_ref<elementwise>{this}, slots...);
    }

    // out[m(i)] = the value at i, for every position i, in one loop (the caller has checked the
    // shapes and the aliasing).
    template <class T, class Mapping>
    constexpr void evaluate_into(T* out, Mapping const& m) const {
        if constexpr (!std::is_same_v<shared_types<elementwise>, type_list<>>) {
            // Common subexpressions: decided once, for the whole statement (S37).
            shared_context<shared_types<elementwise>> ctx;
            auto gather = [&](auto const& node) {
                using node_alias = std::remove_cvref_t<decltype(node)>;
                if constexpr (decltype(ctx)::template holds<node_alias>) {
                    auto& slot = ctx.template slot<node_alias>();
                    if (slot.first == nullptr) {
                        slot.first = &node;
                    } else if (slot.active) {
                        slot.active = same_values(*slot.first, node);
                    }
                }
            };
            visit(gather);
            if (ctx.any_active()) {
                if constexpr (flat_for<typename Mapping::layout_type>) {
                    std::size_t const n = static_cast<std::size_t>(extents_.size());
                    for (std::size_t k = 0; k < n; ++k) {
                        ctx.reset();
                        out[k] = static_cast<T>(read(flat_place{k}, ctx));
                    }
                } else {
                    for_each_position(m.extents(), [&](position<typename Mapping::extents_type> const& p) {
                        ctx.reset();
                        out[m.offset(p)] = static_cast<T>(read(p, ctx));
                    });
                }
                return;
            }
        }
        if constexpr (flat_for<typename Mapping::layout_type>) {
            std::size_t const n = static_cast<std::size_t>(extents_.size());
            if constexpr (std::is_same_v<T, bool> || calls_a_function_v<elementwise>) {
                // A mask: comparisons branch (integers compared on their values, S22), and Clang
                // reports a forced vectorization it cannot do; no hint for truth values, nor for a
                // call of a function (calls_a_function).
                for (std::size_t k = 0; k < n; ++k) out[k] = static_cast<T>(flat(k));
            } else {
                LEVER_MDARRAY_INDEPENDENT_LOOP
                for (std::size_t k = 0; k < n; ++k) out[k] = static_cast<T>(flat(k));
            }
        } else {
            for_each_position(m.extents(), [&](position<typename Mapping::extents_type> const& p) {
                out[m.offset(p)] = static_cast<T>(at(p));
            });
        }
    }

private:
    template <class W, class Ctx>
    constexpr value_type compute(W const& w, Ctx& ctx) const {
        return operands_.apply([&](auto const&... leaf) { return op_(read_shared(leaf, w, ctx)...); });
    }

    Op op_;
    operands<Leaves...> operands_;
    extents_type extents_{};
};

// The trees of common subexpressions (S37), for the node and the named expressions it borrows.
template <class Op, class... L>
struct subtrees<elementwise<Op, L...>> {
    using type = typename concat_lists<type_list<elementwise<Op, L...>>, typename subtrees<L>::type...>::type;
};
template <class E>
struct subtrees<expression_ref<E>> {
    using type = typename concat_lists<type_list<expression_ref<E>>, typename subtrees<E>::type>::type;
};
template <class Op, class... L>
inline constexpr bool pure_tree<elementwise<Op, L...>> = pure_op<Op> && (pure_tree<L> && ...);
template <class E>
inline constexpr bool pure_tree<expression_ref<E>> = pure_tree<E>;
template <class Op, class... L>
inline constexpr bool shareable_node<elementwise<Op, L...>> =
    calls_a_function_v<elementwise<Op, L...>> && pure_tree<elementwise<Op, L...>> &&
    std::is_default_constructible_v<typename elementwise<Op, L...>::value_type>;
template <class E>
inline constexpr bool shareable_node<expression_ref<E>> =
    calls_a_function_v<E> && pure_tree<E> && std::is_default_constructible_v<typename E::value_type> &&
    requires(E const& e, flat_place const& w, shared_context<type_list<>>& ctx) { e.read(w, ctx); };

template <class Op, class... T>
constexpr auto make_elementwise(Op op, T&&... t) {
    return elementwise<Op, operand_t<T>...>(md::move(op), make_operand(md::forward<T>(t))...);
}

// The operation exists on the elements.
template <class Op, class... T>
concept applies = requires(Op const& op, element_t<T> const&... e) { op(e...); };

// Operands of an elementwise operation: at least one array or expression, static
// extents that agree, and the operation defined on the elements.
template <class Op, class... T>
concept elementwise_operands =
    (operand<T> && ...) && (array_operand<T> || ...) && shapes_agree<T...> && applies<Op, T...>;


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

// --- Comparisons and truth values (design/decisions.md S22) ----------------------------------------

// A truth value compares only with a truth value: a bool is not a number.
template <class A, class B>
concept same_truth_kind = std::is_same_v<A, bool> == std::is_same_v<B, bool>;

// Two integers (not bool, not characters): compared on their mathematical values.
template <class A, class B>
concept integer_pair = index_integer<A> && index_integer<B>;

// a < b and a = b on the mathematical values of two integers, without the trap −1 < 0u (the
// comparisons of std::cmp_less and std::cmp_equal, without <utility>).
template <class A, class B>
constexpr bool integer_less(A a, B b) noexcept {
    using common_type = std::common_type_t<A, B>;
    using unsigned_common = std::make_unsigned_t<common_type>;
    if constexpr (std::is_signed_v<A> == std::is_signed_v<B>) {
        return static_cast<common_type>(a) < static_cast<common_type>(b);
    } else if constexpr (std::is_signed_v<A>) {
        return a < 0 || static_cast<unsigned_common>(a) < static_cast<unsigned_common>(b);
    } else {
        return b >= 0 && static_cast<unsigned_common>(a) < static_cast<unsigned_common>(b);
    }
}
template <class A, class B>
constexpr bool integer_equal(A a, B b) noexcept {
    using common_type = std::common_type_t<A, B>;
    using unsigned_common = std::make_unsigned_t<common_type>;
    if constexpr (std::is_signed_v<A> == std::is_signed_v<B>) {
        return static_cast<common_type>(a) == static_cast<common_type>(b);
    } else if constexpr (std::is_signed_v<A>) {
        return a >= 0 && static_cast<unsigned_common>(a) == static_cast<unsigned_common>(b);
    } else {
        return b >= 0 && static_cast<unsigned_common>(a) == static_cast<unsigned_common>(b);
    }
}

// The six comparisons, elementwise: those of the elements (IEEE 754 for floating-point values: a
// comparison with a NaN is false, except ≠), integers compared on their values.
struct less_op {
    template <class A, class B>
        requires same_truth_kind<A, B> && requires(A const& a, B const& b) { a < b; }
    constexpr auto operator()(A const& a, B const& b) const {
        if constexpr (integer_pair<A, B>) {
            return integer_less(a, b);
        } else {
            return promoted<A, B>(a) < promoted<B, A>(b);
        }
    }
};
struct less_equal_op {
    template <class A, class B>
        requires same_truth_kind<A, B> && requires(A const& a, B const& b) { a <= b; }
    constexpr auto operator()(A const& a, B const& b) const {
        if constexpr (integer_pair<A, B>) {
            return !integer_less(b, a);
        } else {
            return promoted<A, B>(a) <= promoted<B, A>(b);
        }
    }
};
struct greater_op {
    template <class A, class B>
        requires same_truth_kind<A, B> && requires(A const& a, B const& b) { a > b; }
    constexpr auto operator()(A const& a, B const& b) const {
        if constexpr (integer_pair<A, B>) {
            return integer_less(b, a);
        } else {
            return promoted<A, B>(a) > promoted<B, A>(b);
        }
    }
};
struct greater_equal_op {
    template <class A, class B>
        requires same_truth_kind<A, B> && requires(A const& a, B const& b) { a >= b; }
    constexpr auto operator()(A const& a, B const& b) const {
        if constexpr (integer_pair<A, B>) {
            return !integer_less(a, b);
        } else {
            return promoted<A, B>(a) >= promoted<B, A>(b);
        }
    }
};
struct equal_op {
    template <class A, class B>
        requires same_truth_kind<A, B> && requires(A const& a, B const& b) { a == b; }
    constexpr auto operator()(A const& a, B const& b) const {
        if constexpr (integer_pair<A, B>) {
            return integer_equal(a, b);
        } else {
            return promoted<A, B>(a) == promoted<B, A>(b);
        }
    }
};
struct not_equal_op {
    template <class A, class B>
        requires same_truth_kind<A, B> && requires(A const& a, B const& b) { a != b; }
    constexpr auto operator()(A const& a, B const& b) const {
        if constexpr (integer_pair<A, B>) {
            return !integer_equal(a, b);
        } else {
            return promoted<A, B>(a) != promoted<B, A>(b);
        }
    }
};

// The connectives, on truth values only (a number is not a truth value): both operands are always
// evaluated (an operand of an elementwise operation is computed before the operation).
struct and_op {
    template <class A, class B>
        requires(std::is_same_v<A, bool> && std::is_same_v<B, bool>)
    constexpr bool operator()(A const& a, B const& b) const noexcept {
        return a && b;
    }
};
struct or_op {
    template <class A, class B>
        requires(std::is_same_v<A, bool> && std::is_same_v<B, bool>)
    constexpr bool operator()(A const& a, B const& b) const noexcept {
        return a || b;
    }
};
struct not_op {
    template <class A>
        requires std::is_same_v<A, bool>
    constexpr bool operator()(A const& a) const noexcept {
        return !a;
    }
};

// The common value of two operands (where, min, max): their common type, unless it would lose
// values — integers of different signedness in an unsigned type (−1 would become 2⁶⁴ − 1) — or mix
// a truth value with a number.
template <class A, class B>
concept common_value =
    same_truth_kind<A, B> && requires { typename std::common_type_t<A, B>; } &&
    (!integer_pair<A, B> || std::is_signed_v<std::common_type_t<A, B>> || (std::is_unsigned_v<A> && std::is_unsigned_v<B>));

template <class A, class B>
using common_value_t = std::common_type_t<A, B>;

// where(c, x, y): x where c holds, y elsewhere, in their common value.
struct where_op {
    template <class Truth, class A, class B>
        requires(std::is_same_v<Truth, bool> && common_value<A, B> &&
                 requires(A const& a, B const& b) {
                     static_cast<common_value_t<A, B>>(a);
                     static_cast<common_value_t<A, B>>(b);
                 })
    constexpr common_value_t<A, B> operator()(Truth const& c, A const& a, B const& b) const {
        if (c) {
            return static_cast<common_value_t<A, B>>(a);
        } else {
            return static_cast<common_value_t<A, B>>(b);
        }
    }
};

template <class T>
constexpr bool is_nan_value(T const& x) noexcept {
    if constexpr (std::is_floating_point_v<T>) {
        return x != x;
    } else {
        static_cast<void>(x);
        return false;
    }
}

// min(a, b), max(a, b) elementwise, in the common value: a NaN wins (as the reductions min and
// max, S19); equal values give the first (min(+0, −0) is +0).
struct lesser_op {
    template <class A, class B>
        requires(common_value<A, B> && requires(common_value_t<A, B> const& x) { x < x; })
    constexpr common_value_t<A, B> operator()(A const& a, B const& b) const {
        using result_type = common_value_t<A, B>;
        result_type const first = static_cast<result_type>(a);
        result_type const second = static_cast<result_type>(b);
        if (is_nan_value(first)) {
            return first;
        } else if (is_nan_value(second) || second < first) {
            return second;
        } else {
            return first;
        }
    }
};
struct greater_of_op {
    template <class A, class B>
        requires(common_value<A, B> && requires(common_value_t<A, B> const& x) { x < x; })
    constexpr common_value_t<A, B> operator()(A const& a, B const& b) const {
        using result_type = common_value_t<A, B>;
        result_type const first = static_cast<result_type>(a);
        result_type const second = static_cast<result_type>(b);
        if (is_nan_value(first)) {
            return first;
        } else if (is_nan_value(second) || first < second) {
            return second;
        } else {
            return first;
        }
    }
};

// --- Integers of different signedness (S26, F1) -------------------------------------------------------

// The trap of C++'s usual arithmetic conversions: a signed and an unsigned integer whose common type
// is unsigned (−1 + 0u is 4294967295). Promoted types are not caught (unsigned char + int is int).
template <class A, class B>
inline constexpr bool unsigned_trap = [] {
    if constexpr (std::is_integral_v<A> && std::is_integral_v<B> && !std::is_same_v<A, bool> &&
                  !std::is_same_v<B, bool>) {
        return std::is_signed_v<A> != std::is_signed_v<B> && std::is_unsigned_v<std::common_type_t<A, B>>;
    } else {
        return false;
    }
}();

// Two arrays (or expressions) of integers of different signedness: refused at compile time, since
// every element would have to be checked; cast one of them (lever::cast).
template <class A, class B>
concept signedness_trap = array_operand<A> && array_operand<B> && unsigned_trap<element_t<A>, element_t<B>>;

// A machine integer x exactly representable in the integer type E.
template <class E, class T>
constexpr bool fits_in(T x) noexcept {
    if constexpr (std::is_signed_v<T> && !std::is_signed_v<E>) {
        return x >= 0 && static_cast<std::make_unsigned_t<T>>(x) <= static_cast<std::make_unsigned_t<E>>(~E(0));
    } else if constexpr (!std::is_signed_v<T> && std::is_signed_v<E>) {
        return x <= static_cast<std::make_unsigned_t<E>>(static_cast<std::make_unsigned_t<E>>(~E(0)) >> 1);
    } else {
        return true;
    }
}

// A scalar of the other signedness takes the element type of the array it meets, when it fits
// exactly (narrow contract, checked once, where the expression is written): counts + 1 for an array
// of std::size_t, ints + 5u for an array of int; counts + (−1) violates the contract.
template <class E, class T>
constexpr E adopted(T const& x) {
    LEVER_PRE(fits_in<E>(x));
    return static_cast<E>(x);
}
template <class Other, class T>
constexpr decltype(auto) adopt(T&& t) {
    if constexpr (scalar_operand<T> && array_operand<Other> && unsigned_trap<std::remove_cvref_t<T>, element_t<Other>>) {
        return adopted<element_t<Other>>(t);
    } else {
        return md::forward<T>(t);
    }
}

} // namespace detail::md

// --- Operators, found by argument-dependent lookup for arrays, views and expressions only ---------

namespace detail::mdops {

#define LEVER_MDARRAY_BINARY_FORM(symbol, functor, held_a, held_b, bound_a, bound_b)                                   \
    template <class A, class B>                                                                                        \
        requires md::elementwise_operands<md::functor, A, B> && (md::held<A> == held_a) && (md::held<B> == held_b)    \
    constexpr auto operator symbol(A&& a bound_a, B&& b bound_b) {                                                     \
        return md::make_elementwise(md::functor{}, md::forward<A>(a), md::forward<B>(b));                              \
    }
#define LEVER_MDARRAY_BINARY_OPERATOR(symbol, functor)                                                                 \
    LEVER_MDARRAY_BINARY_FORM(symbol, functor, true, true, LEVER_LIFETIMEBOUND, LEVER_LIFETIMEBOUND)                   \
    LEVER_MDARRAY_BINARY_FORM(symbol, functor, true, false, LEVER_LIFETIMEBOUND, )                                     \
    LEVER_MDARRAY_BINARY_FORM(symbol, functor, false, true, , LEVER_LIFETIMEBOUND)                                     \
    LEVER_MDARRAY_BINARY_FORM(symbol, functor, false, false, , )

// The arithmetic operators: a scalar of the other signedness adopts the arrays' integer type, two
// arrays of different signedness are refused (F1).
// Four forms per operator, by what each operand is: a named array, view or expression is borrowed by
// the result, which the compilers are told (LEVER_LIFETIMEBOUND, net N1, S39); a temporary is moved
// into it, a scalar copied.
#define LEVER_MDARRAY_ARITHMETIC_FORM(symbol, functor, held_a, held_b, bound_a, bound_b)                               \
    template <class A, class B>                                                                                        \
        requires md::elementwise_operands<md::functor, A, B> && (!md::signedness_trap<A, B>) &&                        \
                 (md::held<A> == held_a) && (md::held<B> == held_b)                                                    \
    constexpr auto operator symbol(A&& a bound_a, B&& b bound_b) {                                                     \
        return md::make_elementwise(md::functor{}, md::adopt<B>(md::forward<A>(a)), md::adopt<A>(md::forward<B>(b)));  \
    }
#define LEVER_MDARRAY_ARITHMETIC_OPERATOR(symbol, functor)                                                             \
    LEVER_MDARRAY_ARITHMETIC_FORM(symbol, functor, true, true, LEVER_LIFETIMEBOUND, LEVER_LIFETIMEBOUND)               \
    LEVER_MDARRAY_ARITHMETIC_FORM(symbol, functor, true, false, LEVER_LIFETIMEBOUND, )                                 \
    LEVER_MDARRAY_ARITHMETIC_FORM(symbol, functor, false, true, , LEVER_LIFETIMEBOUND)                                 \
    LEVER_MDARRAY_ARITHMETIC_FORM(symbol, functor, false, false, , )                                                   \
    template <class A, class B, class integers_of_different_signedness_cast_one_with_lever_cast = void>                \
        requires md::elementwise_operands<md::functor, A, B> && md::signedness_trap<A, B>                              \
    auto operator symbol(A&&, B&&) = delete;

LEVER_MDARRAY_ARITHMETIC_OPERATOR(+, add_op)
LEVER_MDARRAY_ARITHMETIC_OPERATOR(-, subtract_op)
LEVER_MDARRAY_ARITHMETIC_OPERATOR(*, multiply_op)
LEVER_MDARRAY_ARITHMETIC_OPERATOR(/, divide_op)
// Comparisons give a mask (design/decisions.md S22): `a < b` is the set {a < b}, an expression of
// truth values. `==` and `!=` keep their meaning of a regular type (a bool, the equality of two
// arrays); the elementwise ones are lever::equal and lever::not_equal (<lever/notions/mdarray/mask.hpp>).
LEVER_MDARRAY_BINARY_OPERATOR(<, less_op)
LEVER_MDARRAY_BINARY_OPERATOR(<=, less_equal_op)
LEVER_MDARRAY_BINARY_OPERATOR(>, greater_op)
LEVER_MDARRAY_BINARY_OPERATOR(>=, greater_equal_op)
// The connectives of masks, elementwise: both operands are always evaluated.
LEVER_MDARRAY_BINARY_OPERATOR(&&, and_op)
LEVER_MDARRAY_BINARY_OPERATOR(||, or_op)
#undef LEVER_MDARRAY_BINARY_OPERATOR
#undef LEVER_MDARRAY_BINARY_FORM
#undef LEVER_MDARRAY_ARITHMETIC_OPERATOR
#undef LEVER_MDARRAY_ARITHMETIC_FORM

template <class A>
    requires md::elementwise_operands<md::not_op, A> && md::held<A>
constexpr auto operator!(A&& a LEVER_LIFETIMEBOUND) {
    return md::make_elementwise(md::not_op{}, md::forward<A>(a));
}
template <class A>
    requires md::elementwise_operands<md::not_op, A> && (!md::held<A>)
constexpr auto operator!(A&& a) {
    return md::make_elementwise(md::not_op{}, md::forward<A>(a));
}

template <class A>
    requires md::elementwise_operands<md::negate_op, A> && md::held<A>
constexpr auto operator-(A&& a LEVER_LIFETIMEBOUND) {
    return md::make_elementwise(md::negate_op{}, md::forward<A>(a));
}
template <class A>
    requires md::elementwise_operands<md::negate_op, A> && (!md::held<A>)
constexpr auto operator-(A&& a) {
    return md::make_elementwise(md::negate_op{}, md::forward<A>(a));
}
template <class A>
    requires md::elementwise_operands<md::identity_op, A> && md::held<A>
constexpr auto operator+(A&& a LEVER_LIFETIMEBOUND) {
    return md::make_elementwise(md::identity_op{}, md::forward<A>(a));
}
template <class A>
    requires md::elementwise_operands<md::identity_op, A> && (!md::held<A>)
constexpr auto operator+(A&& a) {
    return md::make_elementwise(md::identity_op{}, md::forward<A>(a));
}

// a op= b is a = a op b: in place, b read at the positions written or copied first (aliasing).
#define LEVER_MDARRAY_COMPOUND(symbol, functor)                                                                        \
    template <class T, class E, class L, class B>                                                                      \
        requires md::elementwise_operands<md::functor, lever::mdarray<T, E, L> const&, B> &&                           \
                 (!md::signedness_trap<lever::mdarray<T, E, L> const&, B>) &&                                          \
                 std::is_assignable_v<lever::mdarray<T, E, L>&,                                                        \
                                      md::elementwise<md::functor, md::operand_t<lever::mdarray<T, E, L> const&>,      \
                                                      md::operand_t<B>>>                                               \
    constexpr lever::mdarray<T, E, L>& operator symbol##=(lever::mdarray<T, E, L>& a, B&& b) {                          \
        return a = md::make_elementwise(md::functor{}, static_cast<lever::mdarray<T, E, L> const&>(a),                 \
                                        md::adopt<lever::mdarray<T, E, L> const&>(md::forward<B>(b)));                 \
    }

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

    // In the index notation (<lever/notions/mdarray/indexed.hpp>): F(x[i], x[j]), an expression whose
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
