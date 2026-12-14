// Statistical tests of a session (charter §2.2, rank 4; §7.3, R5; design/decisions.md S16).
//
// A statistical test executable declares its hypotheses to tests/CMakeLists.txt
// (LEVER_STATISTICAL_TESTS), which counts those of the whole session and gives each executable its
// share of the session's level α: α · m / M for m hypotheses out of M (Bonferroni between
// executables), then Holm's step-down procedure among the m (Holm, "A simple sequentially
// rejective multiple test procedure", Scand. J. Statist. 6, 1979). The probability that a session
// rejects any true hypothesis is at most α.
//
// Vocabulary (charter §1): a hypothesis is "rejected" or "not rejected at level α" (test, n, p);
// never "equal". Each hypothesis is a goodness-of-fit: an experiment of n trials, each falling in
// one of k categories of given probabilities, tested by Pearson's chi-square statistic, whose
// p-value is that of the chi-square law with k − 1 degrees of freedom (asymptotic; every expected
// count must be at least 5, Cochran's rule, or the hypothesis is refused as ill-posed).
//
// Seeds: each hypothesis draws from its own counter-based stream, philox4x64(seed, index), so that
// adding a hypothesis changes no other. In a pull request the session seed is fixed (the default
// below): the tests are deterministic, the same verdicts everywhere. A background run sets
// LEVER_STATISTICAL_SEED to a new seed; there, a rejected hypothesis is tested again on a disjoint
// suite (another substream) before the session fails, and its failure opens an issue (the
// background workflow's report).
#pragma once

#include <lever/elementary_functions>
#include <lever/notions/generators/philox4x64.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#if !defined(LEVER_STATISTICAL_HYPOTHESES) || !defined(LEVER_STATISTICAL_FAMILY) || !defined(LEVER_STATISTICAL_ALPHA)
#    define LEVER_STATISTICAL_UNDECLARED 1
#endif

namespace lever::test::statistics {

// ln Γ(a) for a = df / 2, df ≥ 1: a sum of logarithms (Γ(m) = (m − 1)!, Γ(m + 1/2) = √π ·
// (1/2)(3/2)…(m − 1/2)), correctly rounded terms (lever::log): relative error below df · 2^−52.
inline double log_gamma_half(int df) {
    double sum = 0;
    if (df % 2 == 0) {
        for (int i = 2; i < df / 2; ++i) {
            sum += lever::log(static_cast<double>(i));
        }
    } else {
        sum = 0x1.250d048e7a1bdp-1; // ln √π, correctly rounded
        for (int i = 0; i < df / 2; ++i) {
            sum += lever::log(static_cast<double>(i) + 0.5);
        }
    }
    return sum;
}

// P(X ≥ x) for X of the chi-square law with df degrees of freedom: Q(df/2, x/2), the regularized
// upper incomplete gamma function, by its series below a + 1 and by its continued fraction above
// (Press et al., Numerical Recipes, 3rd ed., §6.2, gser and gcf; Lentz's method). Binary64
// arithmetic with lever::exp and lever::log, correctly rounded, so the same bits everywhere;
// checked against mpmath (tools/references/statistics.py): relative error below 1e-11 wherever the
// result is above 1e-300, for df ≤ 1000.
inline double chi_square_survival(double x, int df) {
    if (!(x > 0)) {
        return 1;
    }
    double const a = 0.5 * df, y = 0.5 * x;
    double const log_prefactor = -y + a * lever::log(y) - log_gamma_half(df);
    constexpr double epsilon = 0x1p-56;
    if (y < a + 1) {
        double term = 1 / a, sum = term;
        for (double ap = a; std::fabs(term) >= std::fabs(sum) * epsilon;) {
            ap += 1;
            term *= y / ap;
            sum += term;
        }
        return 1 - sum * lever::exp(log_prefactor);
    }
    constexpr double tiny = 0x1p-1000;
    double b = y + 1 - a, c = 1 / tiny, d = 1 / b, h = d;
    for (int i = 1; i < 100000; ++i) {
        double const an = -i * (i - a);
        b += 2;
        d = an * d + b;
        d = std::fabs(d) < tiny ? tiny : d;
        c = b + an / c;
        c = std::fabs(c) < tiny ? tiny : c;
        d = 1 / d;
        double const factor = d * c;
        h *= factor;
        if (std::fabs(factor - 1) < epsilon) {
            break;
        }
    }
    return lever::exp(log_prefactor) * h;
}

// Holm's step-down procedure at level alpha: the hypotheses rejected, given their p-values.
// Sorted increasingly, p₍ₖ₎ is rejected while p₍ⱼ₎ ≤ alpha / (m − j + 1) for every j ≤ k.
inline std::vector<bool> holm(std::vector<double> const& p, double alpha) {
    std::size_t const m = p.size();
    std::vector<std::size_t> order(m);
    for (std::size_t i = 0; i < m; ++i) {
        order[i] = i;
    }
    for (std::size_t i = 1; i < m; ++i) { // insertion sort: stable, no <algorithm>
        for (std::size_t j = i; j > 0 && p[order[j]] < p[order[j - 1]]; --j) {
            std::size_t const t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    }
    std::vector<bool> rejected(m, false);
    for (std::size_t k = 0; k < m; ++k) {
        if (!(p[order[k]] <= alpha / static_cast<double>(m - k))) {
            break;
        }
        rejected[order[k]] = true;
    }
    return rejected;
}

// Pearson's statistic Σ (O − E)² / E, E = n · probability.
inline double pearson(std::vector<std::uint64_t> const& counts, std::vector<double> const& probabilities) {
    double n = 0;
    for (std::uint64_t const c : counts) {
        n += static_cast<double>(c);
    }
    double statistic = 0;
    for (std::size_t i = 0; i < counts.size(); ++i) {
        double const expected = n * probabilities[i];
        double const difference = static_cast<double>(counts[i]) - expected;
        statistic += difference * difference / expected;
    }
    return statistic;
}

#ifndef LEVER_STATISTICAL_UNDECLARED

// The session's seed in pull requests; a background run sets LEVER_STATISTICAL_SEED.
inline constexpr std::uint64_t fixed_seed = 0x5EED'2026'1206'0001ull;

// A session of hypotheses. An experiment is called as experiment(generator, n) and returns the
// counts of its k categories after n trials, drawing from the generator it receives (or from
// generators seeded by it): the same generator, the same counts.
class session {
public:
    session() {
#    if defined(_MSC_VER)
#        pragma warning(push)
#        pragma warning(disable : 4996) // getenv: read once, before any thread
#    endif
        char const* const text = std::getenv("LEVER_STATISTICAL_SEED");
#    if defined(_MSC_VER)
#        pragma warning(pop)
#    endif
        if (text != nullptr && *text != '\0') {
            seed_ = std::strtoull(text, nullptr, 0);
            background_ = true;
        }
        level_ = LEVER_STATISTICAL_ALPHA * LEVER_STATISTICAL_HYPOTHESES / LEVER_STATISTICAL_FAMILY;
        std::printf("Statistical session: seed %#llx (%s), level %.3g for %d hypotheses (session: %g for %d)\n",
                    static_cast<unsigned long long>(seed_), background_ ? "background" : "fixed", level_,
                    LEVER_STATISTICAL_HYPOTHESES, static_cast<double>(LEVER_STATISTICAL_ALPHA), LEVER_STATISTICAL_FAMILY);
    }

    template <class Experiment>
    void goodness_of_fit(char const* name, std::vector<double> const& probabilities, std::uint64_t n,
                         Experiment experiment) {
        std::size_t const index = hypotheses_.size();
        hypothesis h{name, probabilities, n, {}, 0, 1, false};
        double total = 0;
        for (double const q : probabilities) {
            total += q;
            if (static_cast<double>(n) * q < 5) {
                std::printf("%s: ill-posed (an expected count below 5)\n", name);
                h.ill_posed = true;
            }
        }
        if (std::fabs(total - 1) > 1e-12) {
            std::printf("%s: ill-posed (the probabilities sum to %.17g)\n", name, total);
            h.ill_posed = true;
        }
        run(h, experiment(generators::philox4x64(seed_, index).substream(0), n));
        rerun_.push_back([experiment, index, this](hypothesis& again) {
            run(again, experiment(generators::philox4x64(seed_, index).substream(1), again.n));
        });
        hypotheses_.push_back(h);
    }

    // The verdicts, Holm's procedure, and the exit status: 0 when no hypothesis is rejected.
    int verdict() {
        std::vector<double> p;
        for (auto const& h : hypotheses_) {
            p.push_back(h.p);
        }
        auto const rejected = holm(p, level_);
        bool failed = false;
        for (std::size_t i = 0; i < hypotheses_.size(); ++i) {
            hypothesis& h = hypotheses_[i];
            failed = failed || h.ill_posed;
            report(h, rejected[i]);
            if (rejected[i] && background_) {
                // A rejection in a background run: tested again on a disjoint suite.
                hypothesis again = h;
                rerun_[i](again);
                double const threshold = level_ / static_cast<double>(hypotheses_.size());
                bool const again_rejected = again.p <= threshold;
                std::printf("  again on a disjoint suite: ");
                report(again, again_rejected);
                failed = failed || again_rejected;
            } else {
                failed = failed || rejected[i];
            }
        }
        if (hypotheses_.size() != static_cast<std::size_t>(LEVER_STATISTICAL_HYPOTHESES)) {
            std::printf("%zu hypotheses tested, %d declared in tests/CMakeLists.txt (LEVER_STATISTICAL_TESTS)\n",
                        hypotheses_.size(), LEVER_STATISTICAL_HYPOTHESES);
            failed = true;
        }
        std::fflush(stdout);
        return failed ? 1 : 0;
    }

private:
    struct hypothesis {
        std::string name;
        std::vector<double> probabilities;
        std::uint64_t n;
        std::vector<std::uint64_t> counts;
        double statistic;
        double p;
        bool ill_posed;
    };

    static void run(hypothesis& h, std::vector<std::uint64_t> counts) {
        h.counts = static_cast<std::vector<std::uint64_t>&&>(counts);
        std::uint64_t observed = 0;
        for (std::uint64_t const c : h.counts) {
            observed += c;
        }
        if (h.counts.size() != h.probabilities.size() || observed != h.n) {
            std::printf("%s: the experiment returned %zu categories and %llu trials, not %zu and %llu\n",
                        h.name.c_str(), h.counts.size(), static_cast<unsigned long long>(observed),
                        h.probabilities.size(), static_cast<unsigned long long>(h.n));
            h.ill_posed = true;
            return;
        }
        h.statistic = pearson(h.counts, h.probabilities);
        h.p = chi_square_survival(h.statistic, static_cast<int>(h.counts.size()) - 1);
    }

    void report(hypothesis const& h, bool rejected) const {
        std::printf("%s: %s at level %.3g (chi-square, n = %llu, df = %zu, X2 = %.6g, p = %.6g)\n", h.name.c_str(),
                    rejected ? "REJECTED" : "not rejected", level_, static_cast<unsigned long long>(h.n),
                    h.probabilities.size() - 1, h.statistic, h.p);
    }

    std::uint64_t seed_ = fixed_seed;
    bool background_ = false;
    double level_ = 0;
    std::vector<hypothesis> hypotheses_;
    std::vector<std::function<void(hypothesis&)>> rerun_;
};

#endif

} // namespace lever::test::statistics
