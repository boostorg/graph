#include <boost/graph/adjacency_list.hpp>
#include <boost/range/iterator_range.hpp>
#include <iostream>

int main()
{
    using Graph = boost::adjacency_list<boost::vecS, boost::vecS, boost::directedS>;
    Graph g(4);
    add_edge(0, 1, g);
    add_edge(0, 2, g);
    add_edge(2, 1, g);

    for (auto u : boost::make_iterator_range(vertices(g)))
    {
        std::cout << u << " ->";
        for (auto e : boost::make_iterator_range(out_edges(u, g)))
            std::cout << ' ' << target(e, g);
        std::cout << '\n';
    }
}
