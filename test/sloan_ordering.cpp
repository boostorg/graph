//=======================================================================
// Copyright 2026 Arnaud Becheler
//
// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//=======================================================================

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <utility>
#include <vector>

#include <boost/core/lightweight_test.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/properties.hpp>
#include <boost/graph/sloan_ordering.hpp>
#include <boost/range/iterator_range_core.hpp>

namespace
{

using Graph = boost::adjacency_list< boost::vecS, boost::vecS,
    boost::undirectedS,
    boost::property< boost::vertex_color_t, boost::default_color_type,
        boost::property< boost::vertex_degree_t, int,
            boost::property< boost::vertex_priority_t, double > > > >;
using Vertex = boost::graph_traits< Graph >::vertex_descriptor;

// The Sloan functions read the degree map, they do not fill it.
void fill_degree_map(Graph& g)
{
    auto deg = get(boost::vertex_degree, g);
    for (auto v : boost::make_iterator_range(vertices(g)))
    {
        put(deg, v, static_cast< int >(degree(v, g)));
    }
}

// 0 - 1 - 2 - ... - (n-1)
Graph make_path(std::size_t n)
{
    Graph g(n);
    for (std::size_t i = 0; i + 1 < n; ++i)
    {
        add_edge(i, i + 1, g);
    }
    fill_degree_map(g);
    return g;
}

// Vertex 0 is the center, vertices 1 .. n_leaves are the leaves.
Graph make_star(std::size_t n_leaves)
{
    Graph g(n_leaves + 1);
    for (std::size_t i = 1; i <= n_leaves; ++i)
    {
        add_edge(0, i, g);
    }
    fill_degree_map(g);
    return g;
}

// The graph used by example/sloan_ordering.cpp.
Graph make_example_graph()
{
    using Pair = std::pair< std::size_t, std::size_t >;
    const Pair edges[] = { Pair(0, 3), Pair(0, 5), Pair(1, 2), Pair(1, 4),
        Pair(1, 6), Pair(1, 9), Pair(2, 3), Pair(2, 4), Pair(3, 5), Pair(3, 8),
        Pair(4, 6), Pair(5, 6), Pair(5, 7), Pair(6, 7) };

    Graph g(10);
    for (const Pair& e : edges)
    {
        add_edge(e.first, e.second, g);
    }
    fill_degree_map(g);
    return g;
}

// A graph with n vertices and the given edges, which need not be connected.
Graph make_graph(std::size_t n,
    std::initializer_list< std::pair< std::size_t, std::size_t > > edges)
{
    Graph g(n);
    for (const auto& e : edges)
    {
        add_edge(e.first, e.second, g);
    }
    fill_degree_map(g);
    return g;
}

// Two disjoint paths: 0 - 1 - 2 and 3 - 4.
Graph make_two_paths()
{
    return make_graph(5, { { 0, 1 }, { 1, 2 }, { 3, 4 } });
}

// The output holds each vertex of the component {0, 1, 2} exactly once, and
// nothing else.
void check_is_first_path(const std::vector< Vertex >& order)
{
    BOOST_TEST_EQ(order.size(), 3u);
    std::vector< int > count(5, 0);
    for (Vertex v : order)
    {
        if (BOOST_TEST(v < 5u))
        {
            ++count[v];
        }
    }
    BOOST_TEST_EQ(count[0], 1);
    BOOST_TEST_EQ(count[1], 1);
    BOOST_TEST_EQ(count[2], 1);
    BOOST_TEST_EQ(count[3], 0);
    BOOST_TEST_EQ(count[4], 0);
}

void check_is_permutation(const std::vector< Vertex >& order, const Graph& g)
{
    const std::size_t n = num_vertices(g);
    BOOST_TEST_EQ(order.size(), n);
    std::vector< bool > seen(n, false);
    for (Vertex v : order)
    {
        if (BOOST_TEST(v < n))
        {
            BOOST_TEST(!seen[v]);
            seen[v] = true;
        }
    }
}

// On a path, the deepest level of every rooted level structure is an
// endpoint, so the start and end vertices are the two endpoints.
void test_start_end_vertices_on_path()
{
    Graph g = make_path(5);

    Vertex s = 2;
    const Vertex e = boost::sloan_start_end_vertices(
        g, s, get(boost::vertex_color, g), get(boost::vertex_degree, g));

    BOOST_TEST_EQ(s, 0u);
    BOOST_TEST_EQ(e, 4u);
}

// On a star, the start vertex moves away from the center (vertex 0, the
// largest degree) to the first leaf, and the end vertex is another leaf.
void test_start_end_vertices_on_star()
{
    Graph g = make_star(4);

    Vertex s = 0;
    const Vertex e = boost::sloan_start_end_vertices(
        g, s, get(boost::vertex_color, g), get(boost::vertex_degree, g));

    BOOST_TEST_EQ(s, 1u);
    BOOST_TEST_EQ(e, 2u);
}

// On a cycle every vertex has the maximum degree, including the one in the
// deepest level of the rooted level structure.
void test_start_end_vertices_on_cycle()
{
    Graph g = make_path(6);
    add_edge(5, 0, g);
    fill_degree_map(g);

    Vertex s = 0;
    const Vertex e = boost::sloan_start_end_vertices(
        g, s, get(boost::vertex_color, g), get(boost::vertex_degree, g));

    BOOST_TEST_EQ(s, 0u);
    BOOST_TEST_EQ(e, 3u);
}

// The color map given by the caller is the one the breadth-first searches
// work on: every vertex of a connected graph is left black.
void test_start_end_vertices_uses_given_color_map()
{
    Graph g = make_path(5);
    auto color = get(boost::vertex_color, g);
    for (auto v : boost::make_iterator_range(vertices(g)))
    {
        put(color, v, boost::red_color);
    }

    Vertex s = 0;
    boost::sloan_start_end_vertices(
        g, s, color, get(boost::vertex_degree, g));

    for (auto v : boost::make_iterator_range(vertices(g)))
    {
        BOOST_TEST(get(color, v) == boost::black_color);
    }
}

// On a disconnected graph the start vertex is first the vertex of smallest
// degree (the isolated vertex 3), then moves to a vertex of the component
// whose rooted level structure is deeper. The color map is reset by the
// breadth-first searches, so its initial content does not matter.
void test_start_end_vertices_on_disconnected_graph()
{
    // 0 - 1, 0 - 2, and 3 isolated.
    Graph g = make_graph(4, { { 0, 1 }, { 0, 2 } });
    auto color = get(boost::vertex_color, g);

    // Color map left as constructed.
    Vertex s = 0;
    Vertex e = boost::sloan_start_end_vertices(
        g, s, color, get(boost::vertex_degree, g));
    BOOST_TEST_EQ(s, 1u);
    BOOST_TEST_EQ(e, 2u);

    // Color map filled with black and gray values.
    for (auto v : boost::make_iterator_range(vertices(g)))
    {
        put(color, v, v % 2 == 0 ? boost::black_color : boost::gray_color);
    }
    s = 0;
    e = boost::sloan_start_end_vertices(
        g, s, color, get(boost::vertex_degree, g));
    BOOST_TEST_EQ(s, 1u);
    BOOST_TEST_EQ(e, 2u);
}

// The depth of a rooted level structure is a number of vertices: it can
// exceed what the degree type holds. Here the depth is 256 and the degrees
// are stored in an unsigned char.
void test_start_end_vertices_with_narrow_degree_type()
{
    using NarrowGraph = boost::adjacency_list< boost::vecS, boost::vecS,
        boost::undirectedS,
        boost::property< boost::vertex_color_t, boost::default_color_type,
            boost::property< boost::vertex_degree_t, unsigned char > > >;

    const std::size_t n = 257;
    NarrowGraph g(n);
    for (std::size_t i = 0; i + 1 < n; ++i)
    {
        add_edge(i, i + 1, g);
    }
    auto deg = get(boost::vertex_degree, g);
    for (auto v : boost::make_iterator_range(vertices(g)))
    {
        put(deg, v, static_cast< unsigned char >(degree(v, g)));
    }

    boost::graph_traits< NarrowGraph >::vertex_descriptor s = 0;
    const auto e = boost::sloan_start_end_vertices(
        g, s, get(boost::vertex_color, g), deg);

    BOOST_TEST_EQ(s, 0u);
    BOOST_TEST_EQ(e, n - 1);
}

// With an explicit start and end vertex, the ordering is a permutation of
// the vertices that begins at the start vertex.
void test_ordering_with_given_start_and_end()
{
    Graph g = make_example_graph();
    const Vertex s = 0;
    const Vertex e = 8;

    std::vector< Vertex > order(num_vertices(g));
    const auto last = boost::sloan_ordering(g, s, e, order.begin(),
        get(boost::vertex_color, g), get(boost::vertex_degree, g),
        get(boost::vertex_priority, g));

    BOOST_TEST(last == order.end());
    check_is_permutation(order, g);
    BOOST_TEST_EQ(order.front(), s);
}

// Same, with the weights of the priority function given explicitly.
void test_ordering_with_given_start_end_and_weights()
{
    Graph g = make_example_graph();
    const Vertex s = 0;
    const Vertex e = 8;

    std::vector< Vertex > order(num_vertices(g));
    const auto last = boost::sloan_ordering(g, s, e, order.begin(),
        get(boost::vertex_color, g), get(boost::vertex_degree, g),
        get(boost::vertex_priority, g), 1, 8);

    BOOST_TEST(last == order.end());
    check_is_permutation(order, g);
    BOOST_TEST_EQ(order.front(), s);
}

// With an explicit start and end vertex on a disconnected graph, only the
// component containing them is ordered.
void test_ordering_with_given_start_and_end_on_disconnected_graph()
{
    Graph g = make_two_paths();

    std::vector< Vertex > order;
    boost::sloan_ordering(g, Vertex(0), Vertex(2), std::back_inserter(order),
        get(boost::vertex_color, g), get(boost::vertex_degree, g),
        get(boost::vertex_priority, g));

    check_is_first_path(order);
    if (!order.empty())
    {
        BOOST_TEST_EQ(order.front(), 0u);
    }
}

// Same, with the weights of the priority function given explicitly.
void test_ordering_with_given_start_end_and_weights_on_disconnected_graph()
{
    Graph g = make_two_paths();

    std::vector< Vertex > order;
    boost::sloan_ordering(g, Vertex(0), Vertex(2), std::back_inserter(order),
        get(boost::vertex_color, g), get(boost::vertex_degree, g),
        get(boost::vertex_priority, g), 1, 8);

    check_is_first_path(order);
    if (!order.empty())
    {
        BOOST_TEST_EQ(order.front(), 0u);
    }
}

// Without a start vertex, the algorithm picks one itself. On a path the
// result is the path order, from one endpoint to the other.
void test_ordering_without_start_on_path()
{
    Graph g = make_path(5);

    std::vector< Vertex > order(num_vertices(g));
    const auto last = boost::sloan_ordering(g, order.begin(),
        get(boost::vertex_color, g), get(boost::vertex_degree, g),
        get(boost::vertex_priority, g));

    BOOST_TEST(last == order.end());
    const std::vector< Vertex > expected = { 0, 1, 2, 3, 4 };
    BOOST_TEST_ALL_EQ(
        order.begin(), order.end(), expected.begin(), expected.end());
}

// Same, with the weights of the priority function given explicitly.
void test_ordering_without_start_with_weights_on_star()
{
    Graph g = make_star(4);

    std::vector< Vertex > order(num_vertices(g));
    const auto last = boost::sloan_ordering(g, order.begin(),
        get(boost::vertex_color, g), get(boost::vertex_degree, g),
        get(boost::vertex_priority, g), 1, 2);

    BOOST_TEST(last == order.end());
    check_is_permutation(order, g);
    BOOST_TEST_EQ(order.front(), 1u);
}

// Runs the overload without a start vertex and with the default weights.
std::vector< Vertex > order_without_start(Graph& g)
{
    std::vector< Vertex > order;
    boost::sloan_ordering(g, std::back_inserter(order),
        get(boost::vertex_color, g), get(boost::vertex_degree, g),
        get(boost::vertex_priority, g));
    return order;
}

// Runs the overload without a start vertex and with the given weights.
std::vector< Vertex > order_without_start_with_weights(Graph& g, int w1, int w2)
{
    std::vector< Vertex > order;
    boost::sloan_ordering(g, std::back_inserter(order),
        get(boost::vertex_color, g), get(boost::vertex_degree, g),
        get(boost::vertex_priority, g), w1, w2);
    return order;
}

// Without a start vertex, every vertex of a disconnected graph is ordered,
// including the isolated vertex 3 (the graph of issue #221).
void test_ordering_without_start_on_graph_with_isolated_vertex()
{
    Graph g = make_graph(4, { { 0, 1 }, { 0, 2 } });

    check_is_permutation(order_without_start(g), g);
    check_is_permutation(order_without_start_with_weights(g, 1, 8), g);
}

// Same, on a single edge 0 - 1 with the two isolated vertices 2 and 3.
void test_ordering_without_start_on_graph_with_two_isolated_vertices()
{
    Graph g = make_graph(4, { { 0, 1 } });

    check_is_permutation(order_without_start(g), g);
}

// Same, on two disjoint paths: both of them are ordered.
void test_ordering_without_start_on_two_paths()
{
    Graph g = make_two_paths();

    check_is_permutation(order_without_start(g), g);
    check_is_permutation(order_without_start_with_weights(g, 1, 8), g);
}

// Same, on a graph made only of isolated vertices.
void test_ordering_without_start_on_isolated_vertices()
{
    Graph g = make_graph(3, {});

    check_is_permutation(order_without_start(g), g);
}

// On the graph of issue #221, the component {0, 1, 2} is ordered from its
// start vertex 1 to its end vertex 2, then the isolated vertex 3 follows.
void test_ordering_without_start_on_graph_with_isolated_vertex_order()
{
    Graph g = make_graph(4, { { 0, 1 }, { 0, 2 } });

    const std::vector< Vertex > order = order_without_start(g);
    const std::vector< Vertex > expected = { 1, 0, 2, 3 };
    BOOST_TEST_ALL_EQ(
        order.begin(), order.end(), expected.begin(), expected.end());
}

// Each component is written in one block, the component of the first vertex
// first.
void test_ordering_without_start_on_two_paths_order()
{
    Graph g = make_two_paths();

    const std::vector< Vertex > order = order_without_start(g);
    if (BOOST_TEST_EQ(order.size(), 5u))
    {
        check_is_first_path(
            std::vector< Vertex >(order.begin(), order.begin() + 3));
        std::vector< Vertex > tail(order.begin() + 3, order.end());
        std::sort(tail.begin(), tail.end());
        const std::vector< Vertex > expected_tail = { 3, 4 };
        BOOST_TEST_ALL_EQ(tail.begin(), tail.end(), expected_tail.begin(),
            expected_tail.end());
    }
}

// On a graph without vertices nothing is written, and the output iterator is
// returned as given.
void test_ordering_without_start_on_empty_graph()
{
    Graph g;

    std::vector< Vertex > order(1, 42);
    const auto last = boost::sloan_ordering(g, order.begin(),
        get(boost::vertex_color, g), get(boost::vertex_degree, g),
        get(boost::vertex_priority, g));

    BOOST_TEST(last == order.begin());
    BOOST_TEST_EQ(order.front(), 42u);
    BOOST_TEST(order_without_start(g).empty());
}

// On a directed graph the overloads without a start vertex keep ordering only
// the component of the start vertex they choose, so the output never holds
// more vertices than the graph. With the one-way edge 1 -> 0 it is 1, 0.
void test_ordering_without_start_on_directed_graph()
{
    using DirectedGraph = boost::adjacency_list< boost::vecS, boost::vecS,
        boost::directedS,
        boost::property< boost::vertex_color_t, boost::default_color_type,
            boost::property< boost::vertex_degree_t, int,
                boost::property< boost::vertex_priority_t, double > > > >;
    using DirectedVertex
        = boost::graph_traits< DirectedGraph >::vertex_descriptor;

    DirectedGraph g(2);
    add_edge(1, 0, g);
    auto deg = get(boost::vertex_degree, g);
    for (auto v : boost::make_iterator_range(vertices(g)))
    {
        put(deg, v, static_cast< int >(out_degree(v, g)));
    }

    std::vector< DirectedVertex > order;
    boost::sloan_ordering(g, std::back_inserter(order),
        get(boost::vertex_color, g), deg, get(boost::vertex_priority, g));

    BOOST_TEST(order.size() <= num_vertices(g));
    std::vector< bool > seen(num_vertices(g), false);
    for (DirectedVertex v : order)
    {
        if (BOOST_TEST(v < num_vertices(g)))
        {
            BOOST_TEST(!seen[v]);
            seen[v] = true;
        }
    }
    const std::vector< DirectedVertex > expected = { 1, 0 };
    BOOST_TEST_ALL_EQ(
        order.begin(), order.end(), expected.begin(), expected.end());
}

// With listS vertex storage the vertex index is an interior property filled
// by the caller. Edge 0 - 1, and vertex 2 isolated.
void test_ordering_without_start_on_list_vertex_storage()
{
    using ListGraph = boost::adjacency_list< boost::listS, boost::listS,
        boost::undirectedS,
        boost::property< boost::vertex_index_t, std::size_t,
            boost::property< boost::vertex_color_t, boost::default_color_type,
                boost::property< boost::vertex_degree_t, int,
                    boost::property< boost::vertex_priority_t, double > > > > >;
    using ListVertex = boost::graph_traits< ListGraph >::vertex_descriptor;

    ListGraph g;
    const ListVertex v0 = add_vertex(g);
    const ListVertex v1 = add_vertex(g);
    const ListVertex v2 = add_vertex(g);
    put(boost::vertex_index, g, v0, 0u);
    put(boost::vertex_index, g, v1, 1u);
    put(boost::vertex_index, g, v2, 2u);
    add_edge(v0, v1, g);
    auto deg = get(boost::vertex_degree, g);
    for (auto v : boost::make_iterator_range(vertices(g)))
    {
        put(deg, v, static_cast< int >(degree(v, g)));
    }

    std::vector< ListVertex > order;
    boost::sloan_ordering(g, std::back_inserter(order),
        get(boost::vertex_color, g), deg, get(boost::vertex_priority, g));

    BOOST_TEST_EQ(order.size(), 3u);
    std::vector< std::size_t > indices;
    for (ListVertex v : order)
    {
        indices.push_back(get(boost::vertex_index, g, v));
    }
    std::sort(indices.begin(), indices.end());
    const std::vector< std::size_t > expected = { 0, 1, 2 };
    BOOST_TEST_ALL_EQ(
        indices.begin(), indices.end(), expected.begin(), expected.end());
}

} // namespace

int main()
{
    test_start_end_vertices_on_path();
    test_start_end_vertices_on_star();
    test_start_end_vertices_on_cycle();
    test_start_end_vertices_uses_given_color_map();
    test_start_end_vertices_on_disconnected_graph();
    test_start_end_vertices_with_narrow_degree_type();
    test_ordering_with_given_start_and_end();
    test_ordering_with_given_start_end_and_weights();
    test_ordering_with_given_start_and_end_on_disconnected_graph();
    test_ordering_with_given_start_end_and_weights_on_disconnected_graph();
    test_ordering_without_start_on_path();
    test_ordering_without_start_with_weights_on_star();
    test_ordering_without_start_on_graph_with_isolated_vertex();
    test_ordering_without_start_on_graph_with_two_isolated_vertices();
    test_ordering_without_start_on_two_paths();
    test_ordering_without_start_on_isolated_vertices();
    test_ordering_without_start_on_graph_with_isolated_vertex_order();
    test_ordering_without_start_on_two_paths_order();
    test_ordering_without_start_on_empty_graph();
    test_ordering_without_start_on_directed_graph();
    test_ordering_without_start_on_list_vertex_storage();
    return boost::report_errors();
}
