//=======================================================================
// Copyright (C) 2026 Arnaud Becheler
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//=======================================================================

#include <boost/graph/triangle_count.hpp>

#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/core/lightweight_test.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <set>
#include <utility>
#include <vector>

using undirected_graph = boost::adjacency_list< boost::vecS, boost::vecS, boost::undirectedS >;
using csr_graph = boost::compressed_sparse_row_graph< boost::directedS, boost::no_property, boost::no_property, boost::no_property, std::uint32_t, std::uint64_t >;

using edge_list = std::vector< std::pair< std::size_t, std::size_t > >;
using arc_list = std::vector< std::pair< std::uint32_t, std::uint32_t > >;
using triple = std::array< std::size_t, 3 >;

// Oracle: O(n^3) over the set of distinct, loop-free edges.
std::set< triple > brute_force(std::size_t n, const edge_list& edges)
{
    // Adjacency matrix: self-loops are skipped and duplicate edges collapse.
    std::vector< std::vector< char > > adj(n, std::vector< char >(n, 0));
    for (const auto& e : edges)
    {
        if (e.first != e.second)
        {
            adj[e.first][e.second] = 1;
            adj[e.second][e.first] = 1;
        }
    }
    // Keep every triple a < b < c whose three pairs are adjacent.
    std::set< triple > out;
    for (std::size_t a = 0; a < n; ++a)
    {
        for (std::size_t b = a + 1; b < n; ++b)
        {
            for (std::size_t c = b + 1; c < n; ++c)
            {
                if (adj[a][b] && adj[a][c] && adj[b][c])
                {
                    out.insert(triple { { a, b, c } });
                }
            }
        }
    }
    return out;
}

undirected_graph make_undirected(std::size_t n, const edge_list& edges)
{
    undirected_graph g(n);
    for (const auto& e : edges)
    {
        add_edge(e.first, e.second, g);
    }
    return g;
}

csr_graph make_csr(std::size_t n, const arc_list& sorted_arcs)
{
    const auto num_vertices = static_cast< std::uint32_t >(n);
    const auto num_arcs = static_cast< std::uint64_t >(sorted_arcs.size());
    return csr_graph(boost::edges_are_sorted, sorted_arcs.begin(), sorted_arcs.end(), num_vertices, num_arcs);
}

// Symmetric CSR: both arcs of every edge, as loaded from an undirected file.
csr_graph make_symmetric_csr(std::size_t n, const edge_list& edges)
{
    arc_list arcs;
    for (const auto& e : edges)
    {
        const auto a = static_cast< std::uint32_t >(e.first);
        const auto b = static_cast< std::uint32_t >(e.second);
        arcs.emplace_back(a, b);
        arcs.emplace_back(b, a);
    }
    return csr_graph(boost::edges_are_unsorted_multi_pass, arcs.begin(), arcs.end(), n);
}

// Each edge once, from its lower to its higher index, sorted: the input of
// the sorted_orientation overloads.
arc_list ascending_arcs(const edge_list& edges)
{
    arc_list arcs;
    for (const auto& e : edges)
    {
        if (e.first != e.second)
        {
            const auto low = static_cast< std::uint32_t >((std::min)(e.first, e.second));
            const auto high = static_cast< std::uint32_t >((std::max)(e.first, e.second));
            arcs.emplace_back(low, high);
        }
    }
    std::sort(arcs.begin(), arcs.end());
    return arcs;
}

// The same edges after renumbering the vertices by increasing degree: the
// layout that is fastest for sorted_orientation on skewed graphs.
edge_list renumbered_by_degree(std::size_t n, const edge_list& edges)
{
    std::vector< std::size_t > degree(n, 0);
    for (const auto& e : edges)
    {
        if (e.first != e.second)
        {
            ++degree[e.first];
            ++degree[e.second];
        }
    }
    std::vector< std::size_t > order(n);
    std::iota(order.begin(), order.end(), std::size_t(0));
    auto by_degree = [&](std::size_t a, std::size_t b) { return degree[a] != degree[b] ? degree[a] < degree[b] : a < b; };
    std::sort(order.begin(), order.end(), by_degree);
    std::vector< std::size_t > rank(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        rank[order[i]] = i;
    }
    edge_list renumbered;
    for (const auto& e : edges)
    {
        renumbered.emplace_back(rank[e.first], rank[e.second]);
    }
    return renumbered;
}

// Runs the marking overloads. The flags start set, because their initial
// content must be ignored, and must all be false on return.
template < typename Graph >
std::uint64_t count_triangles(const Graph& g, std::vector< std::uint64_t >* per_vertex = nullptr)
{
    std::vector< unsigned char > flags(num_vertices(g), 1);
    auto index_map = get(boost::vertex_index, g);
    auto mark_map = boost::make_iterator_property_map(flags.begin(), index_map);
    std::uint64_t total = 0;
    if (per_vertex)
    {
        per_vertex->assign(num_vertices(g), 99);
        auto count_map = boost::make_iterator_property_map(per_vertex->begin(), index_map);
        total = boost::graph::triangle_count(g, index_map, mark_map, count_map);
    }
    else
    {
        total = boost::graph::triangle_count(g, index_map, mark_map);
    }
    const auto cleared = std::count(flags.begin(), flags.end(), 0);
    BOOST_TEST_EQ(cleared, std::ptrdiff_t(flags.size()));
    return total;
}

// Fixed graphs shared by the tests below. Each is simple (no parallel
// edges); some have self-loops. Edges are listed out of order and in both
// directions so that adjacency lists are unsorted.
struct fixed_case
{
    std::size_t n;
    edge_list edges;
    std::uint64_t triangles;
};

std::vector< fixed_case > fixed_cases()
{
    std::vector< fixed_case > cases;

    // No vertices; vertices without edges; a single vertex with a self-loop.
    const edge_list no_edges = {};
    const edge_list one_loop = { { 0, 0 } };
    cases.push_back({ 0, no_edges, 0 });
    cases.push_back({ 5, no_edges, 0 });
    cases.push_back({ 1, one_loop, 0 });

    // Two triangles sharing vertex 2, a pendant vertex, two self-loops.
    const edge_list bowtie = { { 3, 4 }, { 2, 0 }, { 1, 2 }, { 4, 2 }, { 0, 1 }, { 2, 3 }, { 5, 4 }, { 2, 2 }, { 5, 5 } };
    cases.push_back({ 6, bowtie, 2 });

    // Wheel: hub 0 and a rim of 6, rim edges listed backwards.
    edge_list wheel;
    for (std::size_t i = 6; i >= 1; --i)
    {
        wheel.emplace_back(i % 6 + 1, i);
        wheel.emplace_back(0, i);
    }
    cases.push_back({ 7, wheel, 6 });

    // K6, edges in descending order.
    edge_list k6;
    for (std::size_t a = 6; a-- > 0;)
    {
        for (std::size_t b = a; b-- > 0;)
        {
            k6.emplace_back(a, b);
        }
    }
    cases.push_back({ 6, k6, 20 });

    // Petersen graph: triangle-free, every degree equal.
    const edge_list petersen = { { 5, 7 }, { 0, 1 }, { 9, 4 }, { 7, 9 }, { 2, 1 }, { 3, 8 }, { 9, 6 }, { 2, 3 }, { 0, 5 }, { 6, 8 }, { 4, 3 }, { 7, 2 }, { 8, 5 }, { 4, 0 }, { 1, 6 } };
    cases.push_back({ 10, petersen, 0 });

    // Octahedron K_{2,2,2}: every pair except (0,5), (1,4), (2,3).
    const edge_list octahedron = { { 4, 5 }, { 0, 1 }, { 3, 5 }, { 0, 2 }, { 3, 4 }, { 0, 3 }, { 2, 5 }, { 0, 4 }, { 2, 4 }, { 1, 2 }, { 1, 5 }, { 1, 3 } };
    cases.push_back({ 6, octahedron, 8 });

    // Skewed degrees: hub 0 joined to everything, a clique on 8..11 and a
    // path 1-2-...-7. The hub has the lowest index and the highest degree.
    edge_list hub_and_clique;
    for (std::size_t i = 11; i >= 1; --i)
    {
        hub_and_clique.emplace_back(i, 0);
    }
    for (std::size_t a = 8; a < 12; ++a)
    {
        for (std::size_t b = a + 1; b < 12; ++b)
        {
            hub_and_clique.emplace_back(b, a);
        }
    }
    for (std::size_t i = 1; i < 7; ++i)
    {
        hub_and_clique.emplace_back(i, i + 1);
    }
    cases.push_back({ 12, hub_and_clique, 16 });

    // Circulant graph on 40 vertices with jumps 1, 2 and 5: the triangles
    // are {i, i+1, i+2}, one per vertex.
    edge_list circulant;
    for (std::size_t i = 0; i < 40; ++i)
    {
        circulant.emplace_back((i + 5) % 40, i);
        circulant.emplace_back(i, (i + 1) % 40);
        circulant.emplace_back((i + 2) % 40, i);
    }
    cases.push_back({ 40, circulant, 40 });

    return cases;
}

// ---------------------------------------------------------------------------
// marking: any simple undirected graph
// ---------------------------------------------------------------------------

void test_marking_counts()
{
    for (const fixed_case& c : fixed_cases())
    {
        const std::set< triple > expected = brute_force(c.n, c.edges);
        BOOST_TEST_EQ(expected.size(), c.triangles);
        std::vector< std::uint64_t > expected_counts(c.n, 0);
        for (const triple& t : expected)
        {
            for (std::size_t v : t)
            {
                ++expected_counts[v];
            }
        }

        const undirected_graph ug = make_undirected(c.n, c.edges);
        const csr_graph cg = make_symmetric_csr(c.n, c.edges);
        BOOST_TEST_EQ(count_triangles(ug), c.triangles);
        BOOST_TEST_EQ(count_triangles(cg), c.triangles);

        std::vector< std::uint64_t > counts;
        BOOST_TEST_EQ(count_triangles(ug, &counts), c.triangles);
        BOOST_TEST(counts == expected_counts);
        BOOST_TEST_EQ(count_triangles(cg, &counts), c.triangles);
        BOOST_TEST(counts == expected_counts);

        // One bit per vertex works as a mark map too.
        std::vector< bool > bits(c.n, true);
        auto index_map = get(boost::vertex_index, ug);
        auto mark_map = boost::make_iterator_property_map(bits.begin(), index_map);
        BOOST_TEST_EQ(boost::graph::triangle_count(ug, index_map, mark_map), c.triangles);
        const auto cleared = std::count(bits.begin(), bits.end(), false);
        BOOST_TEST_EQ(cleared, std::ptrdiff_t(c.n));
    }
}

void test_non_vector_storage()
{
    // listS vertices: descriptors are pointers, the index is a property.
    using index_property = boost::property< boost::vertex_index_t, std::size_t >;
    using list_graph = boost::adjacency_list< boost::listS, boost::listS, boost::undirectedS, index_property >;

    list_graph g;
    std::vector< list_graph::vertex_descriptor > v;
    for (std::size_t i = 0; i < 5; ++i)
    {
        v.push_back(add_vertex(i, g));
    }
    add_edge(v[0], v[1], g);
    add_edge(v[1], v[2], g);
    add_edge(v[2], v[0], g);
    add_edge(v[2], v[3], g);
    add_edge(v[3], v[4], g);
    add_edge(v[4], v[2], g);
    BOOST_TEST_EQ(count_triangles(g), 2u);
}

struct stop_enumeration
{
};

// A callback that throws must not leave marks behind.
void test_throwing_callback_clears_marks()
{
    for (const fixed_case& c : fixed_cases())
    {
        if (c.triangles == 0)
        {
            continue;
        }
        const undirected_graph g = make_undirected(c.n, c.edges);
        std::vector< unsigned char > flags(c.n, 1);
        auto index_map = get(boost::vertex_index, g);
        auto mark_map = boost::make_iterator_property_map(flags.begin(), index_map);
        auto throwing = [](std::size_t, std::size_t, std::size_t) { throw stop_enumeration(); };
        BOOST_TEST_THROWS(boost::graph::for_each_triangle(g, index_map, mark_map, throwing), stop_enumeration);
        const auto cleared = std::count(flags.begin(), flags.end(), 0);
        BOOST_TEST_EQ(cleared, std::ptrdiff_t(c.n));
    }
}

// ---------------------------------------------------------------------------
// sorted_orientation: the caller supplies the sorted upper triangle
// ---------------------------------------------------------------------------

void test_sorted_orientation_counts()
{
    using sorted_directed_graph = boost::adjacency_list< boost::setS, boost::vecS, boost::directedS >;

    for (const fixed_case& c : fixed_cases())
    {
        const arc_list arcs = ascending_arcs(c.edges);

        // A CSR graph, with the graph's own vertex_index.
        const csr_graph dag = make_csr(c.n, arcs);
        BOOST_TEST_EQ(boost::graph::triangle_count(dag, boost::graph::sorted_orientation), c.triangles);

        // A directed adjacency_list with sorted (setS) out-edges.
        sorted_directed_graph ag(c.n);
        for (const auto& a : arcs)
        {
            add_edge(a.first, a.second, ag);
        }
        auto index_map = get(boost::vertex_index, ag);
        BOOST_TEST_EQ(boost::graph::triangle_count(ag, index_map, boost::graph::sorted_orientation), c.triangles);

        // Vertices renumbered by increasing degree.
        const edge_list renumbered = renumbered_by_degree(c.n, c.edges);
        const csr_graph by_degree = make_csr(c.n, ascending_arcs(renumbered));
        BOOST_TEST_EQ(boost::graph::triangle_count(by_degree, boost::graph::sorted_orientation), c.triangles);
    }
}

// The check behind the sorted_orientation precondition accepts the sorted
// upper triangle and nothing else.
void test_sorted_upper_triangle_check()
{
    using unsorted_directed_graph = boost::adjacency_list< boost::vecS, boost::vecS, boost::directedS >;

    auto accepted = [](const arc_list& arcs)
    {
        const csr_graph g = make_csr(3, arcs);
        auto index_map = get(boost::vertex_index, g);
        return boost::graph::triangle_count_detail::is_sorted_upper_triangle(g, index_map);
    };

    const arc_list no_arcs = {};
    const arc_list ascending = { { 0, 1 }, { 0, 2 }, { 1, 2 } };
    BOOST_TEST(accepted(no_arcs));
    BOOST_TEST(accepted(ascending));

    // An adjacency list that does not start above its own vertex.
    const arc_list descending = { { 1, 0 }, { 2, 0 }, { 2, 1 } };
    const arc_list both_arcs = { { 0, 1 }, { 0, 2 }, { 1, 0 }, { 1, 2 }, { 2, 0 }, { 2, 1 } };
    const arc_list self_loop = { { 0, 1 }, { 1, 1 } };
    BOOST_TEST(!accepted(descending));
    BOOST_TEST(!accepted(both_arcs));
    BOOST_TEST(!accepted(self_loop));

    // An adjacency list that is not strictly increasing.
    const arc_list stored_twice = { { 0, 1 }, { 0, 1 } };
    BOOST_TEST(!accepted(stored_twice));

    unsorted_directed_graph unsorted(3);
    add_edge(0, 2, unsorted);
    add_edge(0, 1, unsorted);
    add_edge(1, 2, unsorted);
    auto unsorted_index_map = get(boost::vertex_index, unsorted);
    BOOST_TEST(!boost::graph::triangle_count_detail::is_sorted_upper_triangle(unsorted, unsorted_index_map));
}

// ---------------------------------------------------------------------------
// for_each_triangle
// ---------------------------------------------------------------------------

void test_for_each_triangle_lists_each_triangle_once()
{
    for (const fixed_case& c : fixed_cases())
    {
        const std::set< triple > expected = brute_force(c.n, c.edges);
        std::set< triple > seen;
        std::size_t calls = 0;
        bool ascending = true;
        auto collect = [&](std::size_t u, std::size_t v, std::size_t w)
        {
            ascending = ascending && u < v && v < w;
            triple t = { { u, v, w } };
            std::sort(t.begin(), t.end());
            seen.insert(t);
            ++calls;
        };

        // marking, on an unsorted undirected graph
        const undirected_graph g = make_undirected(c.n, c.edges);
        std::vector< unsigned char > flags(c.n);
        auto index_map = get(boost::vertex_index, g);
        auto mark_map = boost::make_iterator_property_map(flags.begin(), index_map);
        boost::graph::for_each_triangle(g, index_map, mark_map, collect);
        BOOST_TEST(seen == expected);
        BOOST_TEST_EQ(calls, expected.size());

        // merge, on the sorted upper triangle: corners also arrive in
        // increasing index order
        seen.clear();
        calls = 0;
        ascending = true;
        const csr_graph dag = make_csr(c.n, ascending_arcs(c.edges));
        auto dag_index_map = get(boost::vertex_index, dag);
        boost::graph::for_each_triangle(dag, dag_index_map, boost::graph::sorted_orientation, collect);
        BOOST_TEST(seen == expected);
        BOOST_TEST_EQ(calls, expected.size());
        BOOST_TEST(ascending);
    }
}

int main()
{
    test_marking_counts();
    test_non_vector_storage();
    test_throwing_callback_clears_marks();
    test_sorted_orientation_counts();
    test_sorted_upper_triangle_check();
    test_for_each_triangle_lists_each_triangle_once();
    return boost::report_errors();
}
