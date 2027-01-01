#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/triangle_count.hpp>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    using Graph = boost::adjacency_list<boost::vecS, boost::vecS, boost::undirectedS>;
    using Vertex = boost::graph_traits<Graph>::vertex_descriptor;

    // Two triangles sharing vertex 2: {0, 1, 2} and {2, 3, 4}
    Graph g(5);
    add_edge(0, 1, g);
    add_edge(1, 2, g);
    add_edge(2, 0, g);
    add_edge(2, 3, g);
    add_edge(3, 4, g);
    add_edge(4, 2, g);

    // Working storage supplied by the caller: one flag per vertex
    auto index_map = get(boost::vertex_index, g);
    std::vector<unsigned char> flags(num_vertices(g));
    auto mark_map = boost::make_iterator_property_map(flags.begin(), index_map);

    auto total = boost::graph::triangle_count(g, index_map, mark_map);
    assert(total == 2);

    // Number of triangles each vertex belongs to
    std::vector<std::uint64_t> counts(num_vertices(g));
    auto count_map = boost::make_iterator_property_map(counts.begin(), index_map);
    boost::graph::triangle_count(g, index_map, mark_map, count_map);
    assert(counts == std::vector<std::uint64_t>({1, 1, 2, 1, 1}));

    // Visit every triangle once
    auto print = [](Vertex u, Vertex v, Vertex w) { std::cout << u << " " << v << " " << w << "\n"; };
    boost::graph::for_each_triangle(g, index_map, mark_map, print);
}
