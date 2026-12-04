/*
  ==============================================================================

    FreeLineTests.h

    Chooses the calibration's test lines, for 3 points mode. A test is three
    points: end A, end B and the point halfway between. Coordinates are
    (horizontal, height, depth), each from -1 to 1: negative x is left, and z
    is -1 near, 0 mid, 1 far.

    The model is one covariance function, how alike the warp (how far a point
    is heard from an even grid) is expected to be at two points: alike within
    ELL of each other in the frontal plane, growing steadily with depth, and
    mirrored left to right. A line's bend is the warp at its middle less the
    mean of the warp at its ends. The score is the summed squared warp over a
    grid of scoring points, with any slide, turn, stretch or skew of the whole
    space taken out. The lines are chosen greedily: each time, the candidate
    whose passing takes the most expected distortion out of the whole space,
    given the lines chosen already. So the first n are an n-line list.

    It knows nothing of audio or JUCE. With the constants below: 790
    candidates, 243 scoring points, and 50%, 27%, 17%, 13% and 10% of the
    distortion left after 10, 20, 30, 40 and 50 lines.

  ==============================================================================
*/

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <utility>
#include <vector>

namespace FreeLineTests
{
    constexpr double ell = 0.45;        // how far apart in the frontal plane the warp stays alike (1 is half the stage's width)
    constexpr double depthGain = 2.0;   // the warp that grows with depth, against the part that doesn't, as a variance
    constexpr double noise = 0.10;      // the listener's error judging a line, against a typical point's
    constexpr int numTests = 50;
    constexpr double endStep = 0.5;     // ends sit at multiples of this across and up
    constexpr double depths[] { -1.0, 0.0, 1.0 }; // near, mid, far
    constexpr double minSpread = 0.5;   // the least the ends may be apart in the frontal plane
    constexpr double scoreStep = 0.25;  // the spacing of the grid the space is scored on

    using Point = std::array<double, 3>;
    struct Test
    {
        Point a, m, b;       // end A, the middle, end B
        double percentLeft;  // the distortion expected to be left once this line and all before it pass
    };
    struct Result
    {
        std::vector<Test> tests;
        int candidates = 0, scorePoints = 0;
    };

    namespace detail
    {
        using Matrix = std::vector<double>; // row-major

        inline std::vector<Point> grid (double step)
        {
            std::vector<double> axis;
            for (int i = 0; -1.0 + step * i <= 1.0 + 1.0e-9; ++i)
                axis.push_back (-1.0 + step * i);
            std::vector<Point> points;
            for (double x : axis)
                for (double y : axis)
                    for (double z : depths)
                        points.push_back ({ x, y, z });
            return points;
        }

        inline double base (const Point& p, const Point& q)
        {
            const double dx = p[0] - q[0], dy = p[1] - q[1];
            return std::exp (-(dx * dx + dy * dy) / (2.0 * ell * ell)) * (1.0 + depthGain * p[2] * q[2]);
        }
        /// One component of the warp's covariance between two points: parity -1 for the horizontal, +1 for the others
        inline double kernel (const Point& p, const Point& q, double parity)
        {
            return 0.5 * (base (p, q) + parity * base (p, { -q[0], q[1], q[2] }));
        }
    }

    /// The lines, in the order to play them
    inline Result choose (int count = numTests)
    {
        using namespace detail;

        // Every allowed pair of ends, a line and its mirror image being one test
        const auto ends = grid (endStep);
        std::vector<Point> A, B;
        {
            std::set<std::pair<Point, Point>> seen;
            for (size_t i = 0; i < ends.size(); ++i)
                for (size_t j = i + 1; j < ends.size(); ++j)
                {
                    const auto& a = ends[i];
                    const auto& b = ends[j];
                    if (std::hypot (a[0] - b[0], a[1] - b[1]) < minSpread)
                        continue; // too short: and so no line that only changes depth
                    if (std::abs (std::abs (a[2] - b[2]) - 1.0) < 1.0e-9)
                        continue; // its middle must be near, mid or far
                    const auto form = [] (Point p, Point q)
                    {
                        for (auto* point : { &p, &q })
                            for (auto& v : *point)
                                v = std::round (v * 1.0e6) / 1.0e6 + 0.0; // no -0
                        return p < q ? std::pair { p, q } : std::pair { q, p };
                    };
                    const auto kept = std::min (form (a, b), form ({ -a[0], a[1], a[2] }, { -b[0], b[1], b[2] })); // the left-hand copy
                    if (seen.insert (kept).second)
                    {
                        A.push_back (kept.first);
                        B.push_back (kept.second);
                    }
                }
        }
        const size_t n = A.size();
        std::vector<Point> M (n);
        for (size_t k = 0; k < n; ++k)
            for (size_t c = 0; c < 3; ++c)
                M[k][c] = 0.5 * (A[k][c] + B[k][c]);

        // The scoring points, and the projector that takes out any slide, turn, stretch or skew of the whole space:
        // I - G (G'G)^-1 G', with G the points and a column of ones
        const auto S = grid (scoreStep);
        const size_t s = S.size();
        Matrix P (s * s, 0.0);
        {
            double gram[4][8] = {};
            const auto g = [&] (size_t row, int column) { return column < 3 ? S[row][(size_t) column] : 1.0; };
            for (int r = 0; r < 4; ++r)
            {
                for (int c = 0; c < 4; ++c)
                    for (size_t i = 0; i < s; ++i)
                        gram[r][c] += g (i, r) * g (i, c);
                gram[r][4 + r] = 1.0;
            }
            for (int pivot = 0; pivot < 4; ++pivot) // Gauss-Jordan, to its inverse on the right
            {
                int best = pivot;
                for (int r = pivot + 1; r < 4; ++r)
                    if (std::abs (gram[r][pivot]) > std::abs (gram[best][pivot]))
                        best = r;
                std::swap (gram[pivot], gram[best]);
                const double scale = gram[pivot][pivot];
                for (auto& v : gram[pivot])
                    v /= scale;
                for (int r = 0; r < 4; ++r)
                    if (r != pivot)
                    {
                        const double factor = gram[r][pivot];
                        for (int c = 0; c < 8; ++c)
                            gram[r][c] -= factor * gram[pivot][c];
                    }
            }
            for (size_t i = 0; i < s; ++i)
                for (size_t j = 0; j < s; ++j)
                {
                    double fit = 0.0;
                    for (int r = 0; r < 4; ++r)
                        for (int c = 0; c < 4; ++c)
                            fit += g (i, r) * gram[r][4 + c] * g (j, c);
                    P[i * s + j] = (i == j ? 1.0 : 0.0) - fit;
                }
        }

        // For each component of the warp: C, the scored space's covariance with each candidate's bend (projected),
        // and V, the candidates' bends' covariance with each other
        struct Part { Matrix C, V; };
        std::vector<Part> parts;
        double total = 0.0;
        for (double parity : { -1.0, 1.0, 1.0 }) // horizontal, height, depth
        {
            const auto bend = [&] (const Point& x, size_t k) { return kernel (x, M[k], parity) - 0.5 * kernel (x, A[k], parity) - 0.5 * kernel (x, B[k], parity); };
            Matrix raw (s * n), C (s * n, 0.0), V (n * n);
            for (size_t i = 0; i < s; ++i)
                for (size_t k = 0; k < n; ++k)
                    raw[i * n + k] = bend (S[i], k);
            for (size_t i = 0; i < s; ++i)
                for (size_t j = 0; j < s; ++j)
                {
                    const double p = P[i * s + j];
                    if (p == 0.0)
                        continue;
                    const double* from = &raw[j * n];
                    double* to = &C[i * n];
                    for (size_t k = 0; k < n; ++k)
                        to[k] += p * from[k];
                }
            for (size_t j = 0; j < n; ++j)
                for (size_t k = 0; k < n; ++k)
                    V[j * n + k] = bend (M[j], k) - 0.5 * bend (A[j], k) - 0.5 * bend (B[j], k);

            // trace (P K P)
            Matrix KP (s * s, 0.0);
            for (size_t i = 0; i < s; ++i)
                for (size_t j = 0; j < s; ++j)
                {
                    const double k = kernel (S[i], S[j], parity);
                    for (size_t c = 0; c < s; ++c)
                        KP[i * s + c] += k * P[j * s + c];
                }
            for (size_t i = 0; i < s; ++i)
                for (size_t j = 0; j < s; ++j)
                    total += P[i * s + j] * KP[j * s + i];
            parts.push_back ({ std::move (C), std::move (V) });
        }

        Result result;
        result.candidates = (int) n;
        result.scorePoints = (int) s;
        double left = total;
        for (int t = 0; t < count; ++t)
        {
            // What each candidate's passing would take out, and the one that takes out most
            size_t chosen = 0;
            double most = -1.0;
            for (size_t k = 0; k < n; ++k)
            {
                double gain = 0.0;
                for (const auto& part : parts)
                {
                    double squares = 0.0;
                    for (size_t i = 0; i < s; ++i)
                        squares += part.C[i * n + k] * part.C[i * n + k];
                    gain += squares / (part.V[k * n + k] + noise * noise);
                }
                if (gain > most)
                    most = gain, chosen = k;
            }
            left -= most;
            // Given that it passes, what's left of the rest
            for (auto& part : parts)
            {
                const double den = part.V[chosen * n + chosen] + noise * noise;
                const std::vector<double> row (part.V.begin() + (long) (chosen * n), part.V.begin() + (long) (chosen * n + n));
                for (size_t i = 0; i < s; ++i)
                {
                    const double factor = part.C[i * n + chosen] / den;
                    for (size_t k = 0; k < n; ++k)
                        part.C[i * n + k] -= factor * row[k];
                }
                std::vector<double> column (n);
                for (size_t j = 0; j < n; ++j)
                    column[j] = part.V[j * n + chosen];
                for (size_t j = 0; j < n; ++j)
                {
                    const double factor = column[j] / den;
                    for (size_t k = 0; k < n; ++k)
                        part.V[j * n + k] -= factor * row[k];
                }
            }
            result.tests.push_back ({ A[chosen], M[chosen], B[chosen], 100.0 * std::sqrt (std::max (left, 0.0) / total) });
        }
        return result;
    }
}
