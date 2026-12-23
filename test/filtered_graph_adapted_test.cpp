//=======================================================================
// Copyright 2026 Arnaud Becheler
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//=======================================================================

// filtered_graph over a user graph type adapted to the BGL through a
// graph_traits specialization that defines every associated type.

#include <boost/graph/filtered_graph.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/iterator/counting_iterator.hpp>

#include <cstddef>
#include <iterator>
#include <utility>
#include <vector>

namespace adapted
{
using vertex = int;
using edge = std::pair< vertex, vertex >;
using edge_list = std::vector< edge >;

struct graph
{
    explicit graph(std::size_t n) : out(n), in(n) {}

    void add(vertex u, vertex v)
    {
        out[u].push_back(edge(u, v));
        in[v].push_back(edge(u, v));
        all.push_back(edge(u, v));
    }

    std::vector< edge_list > out;
    std::vector< edge_list > in;
    edge_list all;
};

struct traversal_tag : boost::bidirectional_graph_tag,
                       boost::adjacency_graph_tag,
                       boost::vertex_list_graph_tag,
                       boost::edge_list_graph_tag
{
};
} // namespace adapted

namespace boost
{
template <> struct graph_traits< adapted::graph >
{
    using vertex_descriptor = adapted::vertex;
    using edge_descriptor = adapted::edge;
    using directed_category = directed_tag;
    using edge_parallel_category = allow_parallel_edge_tag;
    using traversal_category = adapted::traversal_tag;

    using out_edge_iterator = adapted::edge_list::const_iterator;
    using in_edge_iterator = adapted::edge_list::const_iterator;
    using edge_iterator = adapted::edge_list::const_iterator;
    using vertex_iterator = counting_iterator< adapted::vertex >;

    using degree_size_type = std::size_t;
    using vertices_size_type = std::size_t;
    using edges_size_type = std::size_t;

    static vertex_descriptor null_vertex() { return -1; }
};
} // namespace boost

namespace adapted
{
using traits = boost::graph_traits< graph >;

vertex source(const edge& e, const graph&) { return e.first; }
vertex target(const edge& e, const graph&) { return e.second; }

std::pair< traits::out_edge_iterator, traits::out_edge_iterator > out_edges(
    vertex u, const graph& g)
{
    return std::make_pair(g.out[u].begin(), g.out[u].end());
}

std::pair< traits::in_edge_iterator, traits::in_edge_iterator > in_edges(
    vertex u, const graph& g)
{
    return std::make_pair(g.in[u].begin(), g.in[u].end());
}

std::pair< traits::edge_iterator, traits::edge_iterator > edges(const graph& g)
{
    return std::make_pair(g.all.begin(), g.all.end());
}

std::pair< traits::vertex_iterator, traits::vertex_iterator > vertices(
    const graph& g)
{
    return std::make_pair(traits::vertex_iterator(0),
        traits::vertex_iterator(static_cast< vertex >(g.out.size())));
}

std::size_t num_vertices(const graph& g) { return g.out.size(); }
std::size_t num_edges(const graph& g) { return g.all.size(); }

// Hides the edge 0 -> 2.
struct edge_filter
{
    bool operator()(const edge& e) const { return e != edge(0, 2); }
};

// Hides the vertex 4.
struct vertex_filter
{
    bool operator()(vertex v) const { return v != 4; }
};
} // namespace adapted

template < class Iterator >
std::vector< typename std::iterator_traits< Iterator >::value_type > collect(
    std::pair< Iterator, Iterator > range)
{
    return std::vector< typename std::iterator_traits< Iterator >::value_type >(
        range.first, range.second);
}

int main()
{
    using adapted::edge;
    using adapted::edge_list;
    using filtered = boost::filtered_graph< adapted::graph,
        adapted::edge_filter, adapted::vertex_filter >;

    adapted::graph g(5);
    g.add(0, 1);
    g.add(0, 2);
    g.add(1, 2);
    g.add(2, 3);
    g.add(2, 4);
    g.add(3, 0);
    g.add(3, 4);

    const filtered fg(g, adapted::edge_filter(), adapted::vertex_filter());

    // IncidenceGraph
    BOOST_TEST(collect(out_edges(0, fg)) == edge_list({ edge(0, 1) }));
    BOOST_TEST(collect(out_edges(2, fg)) == edge_list({ edge(2, 3) }));
    BOOST_TEST(collect(out_edges(3, fg)) == edge_list({ edge(3, 0) }));
    BOOST_TEST_EQ(out_degree(0, fg), 1u);
    BOOST_TEST_EQ(out_degree(2, fg), 1u);
    BOOST_TEST_EQ(source(edge(2, 3), fg), 2);
    BOOST_TEST_EQ(target(edge(2, 3), fg), 3);

    // BidirectionalGraph
    BOOST_TEST(collect(in_edges(2, fg)) == edge_list({ edge(1, 2) }));
    BOOST_TEST(collect(in_edges(0, fg)) == edge_list({ edge(3, 0) }));
    BOOST_TEST_EQ(in_degree(2, fg), 1u);
    BOOST_TEST_EQ(degree(2, fg), 2u);

    // AdjacencyGraph
    BOOST_TEST(
        collect(adjacent_vertices(0, fg)) == std::vector< int >({ 1 }));
    BOOST_TEST(
        collect(adjacent_vertices(3, fg)) == std::vector< int >({ 0 }));

    // VertexListGraph
    BOOST_TEST(collect(vertices(fg)) == std::vector< int >({ 0, 1, 2, 3 }));

    // EdgeListGraph
    BOOST_TEST(collect(edges(fg))
        == edge_list({ edge(0, 1), edge(1, 2), edge(2, 3), edge(3, 0) }));

    // The counts are those of the underlying graph: filtering does not
    // change them.
    BOOST_TEST_EQ(num_vertices(fg), 5u);
    BOOST_TEST_EQ(num_edges(fg), 7u);

    BOOST_TEST_EQ(boost::graph_traits< filtered >::null_vertex(), -1);

    return boost::report_errors();
}
