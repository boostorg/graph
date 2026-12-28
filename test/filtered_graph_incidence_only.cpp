//=======================================================================
// Copyright 2026 Arnaud Becheler
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//=======================================================================

// filtered_graph over a user graph type that only models IncidenceGraph:
// its graph_traits specialization has no in_edge_iterator, vertex_iterator,
// edge_iterator, vertices_size_type or edges_size_type.

#include <boost/graph/filtered_graph.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/core/lightweight_test.hpp>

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
    std::vector< edge_list > out;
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
    using traversal_category = incidence_graph_tag;

    using out_edge_iterator = adapted::edge_list::const_iterator;
    using degree_size_type = std::size_t;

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

// Hides the edge 0 -> 2.
struct edge_filter
{
    bool operator()(const edge& e) const { return e != edge(0, 2); }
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
    using filtered
        = boost::filtered_graph< adapted::graph, adapted::edge_filter >;

    adapted::graph g;
    g.out.resize(3);
    g.out[0].push_back(edge(0, 1));
    g.out[0].push_back(edge(0, 2));
    g.out[1].push_back(edge(1, 2));

    const filtered fg(g, adapted::edge_filter());

    BOOST_TEST(collect(out_edges(0, fg)) == edge_list({ edge(0, 1) }));
    BOOST_TEST(collect(out_edges(1, fg)) == edge_list({ edge(1, 2) }));
    BOOST_TEST(collect(out_edges(2, fg)).empty());
    BOOST_TEST_EQ(out_degree(0, fg), 1u);
    BOOST_TEST(
        collect(adjacent_vertices(0, fg)) == std::vector< int >({ 1 }));

    return boost::report_errors();
}
