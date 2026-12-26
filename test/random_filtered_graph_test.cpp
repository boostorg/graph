// Distributed under the Boost Software License, Version 1.0.
// (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#include <boost/graph/random.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/filtered_graph.hpp>
#include <boost/core/lightweight_test.hpp>
#include <cstddef>

namespace
{
    // Sampling from four items maps 1 to index 1, from two items to index 0.
    // Both indices are valid in the filtered range.
    struct generator
    {
        using result_type = unsigned;
        static constexpr result_type min() { return 0; }
        static constexpr result_type max() { return 3; }

        result_type operator()()
        {
            ++calls;
            return value;
        }

        unsigned value;
        unsigned calls;
    };
}

int main()
{
    using Graph = boost::adjacency_list< boost::vecS, boost::vecS,
        boost::undirectedS >;
    Graph g(4);
    add_edge(0, 1, g);
    const auto first = add_edge(1, 3, g).first;
    add_edge(2, 3, g);
    const auto last = add_edge(3, 3, g).first;

    const auto odd = [](std::size_t v) { return v % 2 != 0; };
    const auto two = boost::make_filtered_graph(g, boost::keep_all(), odd);
    generator gen = { 1, 0 };
    BOOST_TEST_EQ(boost::random_vertex(two, gen), 1u);
    BOOST_TEST(boost::random_edge(two, gen) == first);

    // A single visible vertex and its self-loop need no random draw.
    const auto only_last = [](std::size_t v) { return v == 3; };
    const auto one
        = boost::make_filtered_graph(g, boost::keep_all(), only_last);
    generator zero = { 0, 0 };
    BOOST_TEST_EQ(boost::random_vertex(one, zero), 3u);
    BOOST_TEST(boost::random_edge(one, zero) == last);
    BOOST_TEST_EQ(zero.calls, 0u);

    const auto loop = [last](Graph::edge_descriptor e) { return e == last; };
    const auto edge_only = boost::make_filtered_graph(g, loop);
    BOOST_TEST(boost::random_edge(edge_only, zero) == last);
    BOOST_TEST_EQ(zero.calls, 0u);

    return boost::report_errors();
}
