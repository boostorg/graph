//=======================================================================
// Copyright 2026 Arnaud Becheler
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//=======================================================================

// filtered_graph over a user graph type that only models VertexListGraph:
// its graph_traits specialization has no out_edge_iterator, in_edge_iterator,
// edge_iterator, degree_size_type or edges_size_type.

#include <boost/graph/filtered_graph.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/iterator/counting_iterator.hpp>

#include <cstddef>
#include <utility>
#include <vector>

namespace adapted
{
using vertex = int;

struct graph
{
    std::size_t n;
};
} // namespace adapted

namespace boost
{
template <> struct graph_traits< adapted::graph >
{
    using vertex_descriptor = adapted::vertex;
    using edge_descriptor = std::pair< adapted::vertex, adapted::vertex >;
    using directed_category = directed_tag;
    using edge_parallel_category = allow_parallel_edge_tag;
    using traversal_category = vertex_list_graph_tag;

    using vertex_iterator = counting_iterator< adapted::vertex >;
    using vertices_size_type = std::size_t;

    static vertex_descriptor null_vertex() { return -1; }
};
} // namespace boost

namespace adapted
{
using traits = boost::graph_traits< graph >;

std::pair< traits::vertex_iterator, traits::vertex_iterator > vertices(
    const graph& g)
{
    return std::make_pair(traits::vertex_iterator(0),
        traits::vertex_iterator(static_cast< vertex >(g.n)));
}

std::size_t num_vertices(const graph& g) { return g.n; }

// Hides the vertex 1.
struct vertex_filter
{
    bool operator()(vertex v) const { return v != 1; }
};
} // namespace adapted

int main()
{
    using filtered = boost::filtered_graph< adapted::graph, boost::keep_all,
        adapted::vertex_filter >;

    const adapted::graph g = { 4 };
    const filtered fg(g, boost::keep_all(), adapted::vertex_filter());

    const auto range = vertices(fg);
    const std::vector< int > seen(range.first, range.second);
    BOOST_TEST(seen == std::vector< int >({ 0, 2, 3 }));
    // The count is that of the underlying graph: filtering does not change it.
    BOOST_TEST_EQ(num_vertices(fg), 4u);

    return boost::report_errors();
}
