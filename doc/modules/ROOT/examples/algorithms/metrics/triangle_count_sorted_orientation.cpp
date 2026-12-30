#include <boost/graph/compressed_sparse_row_graph.hpp>
#include <boost/graph/triangle_count.hpp>
#include <cassert>
#include <iostream>
#include <utility>
#include <vector>

int main() {
    using Graph = boost::compressed_sparse_row_graph<boost::directedS>;
    using Vertex = boost::graph_traits<Graph>::vertex_descriptor;

    // Two triangles sharing vertex 2: {0, 1, 2} and {2, 3, 4}.
    // Each edge is listed once, from its lower to its higher vertex index, in sorted order.
    std::vector<std::pair<std::size_t, std::size_t>> arcs = {{0, 1}, {0, 2}, {1, 2}, {2, 3}, {2, 4}, {3, 4}};
    Graph dag(boost::edges_are_sorted, arcs.begin(), arcs.end(), 5);

    // No working storage is needed
    auto total = boost::graph::triangle_count(dag, boost::graph::sorted_orientation);
    assert(total == 2);

    // Visit every triangle once, corners in increasing index order
    auto index_map = get(boost::vertex_index, dag);
    auto print = [](Vertex u, Vertex v, Vertex w) { std::cout << u << " " << v << " " << w << "\n"; };
    boost::graph::for_each_triangle(dag, index_map, boost::graph::sorted_orientation, print);
}
