// Copyright 2004 The Trustees of Indiana University.

// Use, modification and distribution is subject to the Boost Software
// License, Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

//  Authors: Douglas Gregor
//           Andrew Lumsdaine
#include <boost/config.hpp>

#ifdef BOOST_MSVC
// Without disabling this we get hard errors about initialialized pointers:
#pragma warning(disable : 4703)
#endif

#include <boost/graph/fruchterman_reingold.hpp>
#include <boost/graph/random_layout.hpp>
#include <boost/graph/kamada_kawai_spring_layout.hpp>
#include <boost/graph/circle_layout.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/property_map/function_property_map.hpp>
#include <boost/graph/point_traits.hpp>
#include <boost/random/linear_congruential.hpp>
#include <boost/core/lightweight_test.hpp>
#include <iostream>
#include <boost/limits.hpp>
#include <boost/graph/filtered_graph.hpp>
#include <fstream>
#include <string>
#include <vector>
using namespace boost;

enum vertex_position_t
{
    vertex_position
};
namespace boost
{
BOOST_INSTALL_PROPERTY(vertex, position);
}

typedef square_topology<>::point_type point;

template < typename Graph, typename PositionMap, typename Topology >
void print_graph_layout(
    const Graph& g, PositionMap position, const Topology& topology)
{
    typedef typename Topology::point_type Point;
    // Find min/max ranges
    Point min_point = position[*vertices(g).first], max_point = min_point;
    BGL_FORALL_VERTICES_T(v, g, Graph)
    {
        min_point = topology.pointwise_min(min_point, position[v]);
        max_point = topology.pointwise_max(max_point, position[v]);
    }

    for (int y = (int)min_point[1]; y <= (int)max_point[1]; ++y)
    {
        for (int x = (int)min_point[0]; x <= (int)max_point[0]; ++x)
        {
            typename graph_traits< Graph >::vertex_iterator vi, vi_end;
            // Find vertex at this position
            typename graph_traits< Graph >::vertices_size_type index = 0;
            for (boost::tie(vi, vi_end) = vertices(g); vi != vi_end;
                 ++vi, ++index)
            {
                if ((int)position[*vi][0] == x && (int)position[*vi][1] == y)
                    break;
            }

            if (vi == vi_end)
                std::cout << ' ';
            else
                std::cout << (char)(index + 'A');
        }
        std::cout << std::endl;
    }
}

template < typename Graph, typename PositionMap >
void dump_graph_layout(std::string name, const Graph& g, PositionMap position)
{
    std::ofstream out((name + ".dot").c_str());
    out << "graph " << name << " {" << std::endl;

    typename graph_traits< Graph >::vertex_iterator vi, vi_end;
    for (boost::tie(vi, vi_end) = vertices(g); vi != vi_end; ++vi)
    {
        out << "  n" << get(vertex_index, g, *vi) << "[ pos=\""
            << (int)position[*vi][0] + 25 << ", " << (int)position[*vi][1] + 25
            << "\" ];\n";
    }

    typename graph_traits< Graph >::edge_iterator ei, ei_end;
    for (boost::tie(ei, ei_end) = edges(g); ei != ei_end; ++ei)
    {
        out << "  n" << get(vertex_index, g, source(*ei, g)) << " -- n"
            << get(vertex_index, g, target(*ei, g)) << ";\n";
    }
    out << "}\n";
}

typedef adjacency_list< vecS, vecS, undirectedS > scale_test_graph;

// Hides vertex 0.
struct hide_vertex_zero
{
    bool operator()(graph_traits< scale_test_graph >::vertex_descriptor v) const
    {
        return v != 0;
    }
};

point make_point(double x, double y)
{
    point p;
    p[0] = x;
    p[1] = y;
    return p;
}

void check_point(const point& actual, double x, double y)
{
    BOOST_TEST_EQ(actual[0], x);
    BOOST_TEST_EQ(actual[1], y);
}

// Scales g into the box from (2, 4) to (12, 24), whose center is (7, 14).
template < typename Graph >
void scale_into_box(const Graph& g, std::vector< point >& positions)
{
    square_topology<> topology(1.0);
    scale_graph(g,
        make_iterator_property_map(positions.begin(), get(vertex_index, g)),
        topology, make_point(2., 4.), make_point(12., 24.));
}

// The bounding box of the positions is mapped onto the given box.
void test_scale_graph_maps_bounding_box()
{
    scale_test_graph g(3);
    std::vector< point > positions
        = { make_point(-1., -1.), make_point(1., 3.), make_point(0., 1.) };

    scale_into_box(g, positions);

    check_point(positions[0], 2., 4.);
    check_point(positions[1], 12., 24.);
    check_point(positions[2], 7., 14.);
}

// A lone vertex has a zero-size bounding box and lands on the box center.
void test_scale_graph_single_vertex()
{
    scale_test_graph g(1);
    std::vector< point > positions = { make_point(3., -8.) };

    scale_into_box(g, positions);

    check_point(positions[0], 7., 14.);
}

// An axis on which all positions agree is centered, the other is stretched.
void test_scale_graph_zero_extent_axis()
{
    scale_test_graph g(2);
    std::vector< point > positions
        = { make_point(-1., -1.), make_point(-1., 5.) };

    scale_into_box(g, positions);

    check_point(positions[0], 7., 4.);
    check_point(positions[1], 7., 24.);
}

// Hidden vertices neither widen the bounding box nor move.
void test_scale_graph_hidden_vertices()
{
    scale_test_graph g(4);
    filtered_graph< scale_test_graph, keep_all, hide_vertex_zero > view(
        g, keep_all(), hide_vertex_zero());
    std::vector< point > positions
        = { make_point(100., 100.), make_point(-1., -1.), make_point(1., 3.),
              make_point(0., 1.) };

    scale_into_box(view, positions);

    check_point(positions[0], 100., 100.);
    check_point(positions[1], 2., 4.);
    check_point(positions[2], 12., 24.);
    check_point(positions[3], 7., 14.);
}

void test_scale_empty_filtered_graph()
{
    adjacency_list<> g(3);
    const auto view = make_filtered_graph(
        g, keep_all(), +[](std::size_t) { return false; });

    // No position may be accessed when the view has no vertices.
    point pos = {};
    auto positions = make_function_property_map< std::size_t >(
        [&](std::size_t) -> point& {
            BOOST_ERROR("Unexpected position access");
            return pos;
        });
    square_topology<> topology(1.0);
    scale_graph(view, positions, topology, topology.origin(), topology.center());
}

template < typename Graph >
void test_circle_layout(
    Graph*, typename graph_traits< Graph >::vertices_size_type n)
{
    typedef typename graph_traits< Graph >::vertex_iterator vertex_iterator;
    typedef
        typename graph_traits< Graph >::vertices_size_type vertices_size_type;

    Graph g(n);

    // Initialize vertex indices
    vertex_iterator vi = vertices(g).first;
    for (vertices_size_type i = 0; i < n; ++i, ++vi)
        put(vertex_index, g, *vi, i);

    circle_graph_layout(g, get(vertex_position, g), 10.0);

    std::cout << "Regular polygon layout with " << n << " points.\n";
    square_topology<> topology;
    print_graph_layout(g, get(vertex_position, g), topology);
}

struct simple_edge
{
    int first, second;
};

struct kamada_kawai_done
{
    kamada_kawai_done() : last_delta() {}

    template < typename Graph >
    bool operator()(double delta_p,
        typename boost::graph_traits< Graph >::vertex_descriptor /*p*/,
        const Graph& /*g*/, bool global)
    {
        if (global)
        {
            double diff = last_delta - delta_p;
            if (diff < 0)
                diff = -diff;
            last_delta = delta_p;
            return diff < 0.01;
        }
        else
        {
            return delta_p < 0.01;
        }
    }

    double last_delta;
};

template < typename Graph > void test_triangle(Graph*)
{
    typedef typename graph_traits< Graph >::vertex_descriptor vertex_descriptor;
    typedef typename graph_traits< Graph >::edge_descriptor edge_descriptor;

    Graph g;

    vertex_descriptor u = add_vertex(g);
    put(vertex_index, g, u, 0);
    vertex_descriptor v = add_vertex(g);
    put(vertex_index, g, v, 1);
    vertex_descriptor w = add_vertex(g);
    put(vertex_index, g, w, 2);

    edge_descriptor e1 = add_edge(u, v, g).first;
    put(edge_weight, g, e1, 1.0);
    edge_descriptor e2 = add_edge(v, w, g).first;
    put(edge_weight, g, e2, 1.0);
    edge_descriptor e3 = add_edge(w, u, g).first;
    put(edge_weight, g, e3, 1.0);

    circle_graph_layout(g, get(vertex_position, g), 25.0);

    bool ok = kamada_kawai_spring_layout(g, get(vertex_position, g),
        get(edge_weight, g), square_topology<>(50.0), side_length(50.0));
    BOOST_TEST(ok);

    std::cout << "Triangle layout (Kamada-Kawai).\n";
    print_graph_layout(g, get(vertex_position, g));
}

template < typename Graph > void test_cube(Graph*)
{
    enum
    {
        A,
        B,
        C,
        D,
        E,
        F,
        G,
        H
    };
    simple_edge cube_edges[12]
        = { { A, E }, { A, B }, { A, D }, { B, F }, { B, C }, { C, D },
              { C, G }, { D, H }, { E, H }, { E, F }, { F, G }, { G, H } };

    Graph g(&cube_edges[0], &cube_edges[12], 8);

    typedef typename graph_traits< Graph >::edge_iterator edge_iterator;
    typedef typename graph_traits< Graph >::vertex_iterator vertex_iterator;

    vertex_iterator vi, vi_end;
    int i = 0;
    for (boost::tie(vi, vi_end) = vertices(g); vi != vi_end; ++vi)
        put(vertex_index, g, *vi, i++);

    edge_iterator ei, ei_end;
    for (boost::tie(ei, ei_end) = edges(g); ei != ei_end; ++ei)
    {
        put(edge_weight, g, *ei, 1.0);
        std::cerr << "(" << (char)(get(vertex_index, g, source(*ei, g)) + 'A')
                  << ", " << (char)(get(vertex_index, g, target(*ei, g)) + 'A')
                  << ") ";
    }
    std::cerr << std::endl;

    circle_graph_layout(g, get(vertex_position, g), 25.0);

    bool ok = kamada_kawai_spring_layout(g, get(vertex_position, g),
        get(edge_weight, g), square_topology<>(50.0), side_length(50.0),
        kamada_kawai_done());
    BOOST_TEST(ok);

    std::cout << "Cube layout (Kamada-Kawai).\n";
    print_graph_layout(g, get(vertex_position, g), square_topology<>(50.));

    dump_graph_layout("cube", g, get(vertex_position, g));

    minstd_rand gen(42);
    typedef square_topology<> Topology;
    Topology topology(gen, 50.0);
    std::vector< Topology::point_difference_type > displacements(
        num_vertices(g));
    rectangle_topology<> rect_top(gen, 0, 0, 50, 50);
    random_graph_layout(g, get(vertex_position, g), rect_top);

    fruchterman_reingold_force_directed_layout(g, get(vertex_position, g),
        topology, square_distance_attractive_force(),
        square_distance_repulsive_force(), all_force_pairs(),
        linear_cooling< double >(100),
        make_iterator_property_map(displacements.begin(), get(vertex_index, g),
            Topology::point_difference_type()));

    std::cout << "Cube layout (Fruchterman-Reingold).\n";
    print_graph_layout(g, get(vertex_position, g), square_topology<>(50.));

    dump_graph_layout("cube-fr", g, get(vertex_position, g));
}

template < typename Graph > void test_triangular(Graph*)
{
    enum
    {
        A,
        B,
        C,
        D,
        E,
        F,
        G,
        H,
        I,
        J
    };
    simple_edge triangular_edges[18] = { { A, B }, { A, C }, { B, C }, { B, D },
        { B, E }, { C, E }, { C, F }, { D, E }, { D, G }, { D, H }, { E, F },
        { E, H }, { E, I }, { F, I }, { F, J }, { G, H }, { H, I }, { I, J } };

    Graph g(&triangular_edges[0], &triangular_edges[18], 10);

    typedef typename graph_traits< Graph >::edge_iterator edge_iterator;
    typedef typename graph_traits< Graph >::vertex_iterator vertex_iterator;

    vertex_iterator vi, vi_end;
    int i = 0;
    for (boost::tie(vi, vi_end) = vertices(g); vi != vi_end; ++vi)
        put(vertex_index, g, *vi, i++);

    edge_iterator ei, ei_end;
    for (boost::tie(ei, ei_end) = edges(g); ei != ei_end; ++ei)
    {
        put(edge_weight, g, *ei, 1.0);
        std::cerr << "(" << (char)(get(vertex_index, g, source(*ei, g)) + 'A')
                  << ", " << (char)(get(vertex_index, g, target(*ei, g)) + 'A')
                  << ") ";
    }
    std::cerr << std::endl;

    typedef square_topology<> Topology;
    minstd_rand gen(42);
    Topology topology(gen, 50.0);
    Topology::point_type origin;
    origin[0] = origin[1] = 50.0;
    Topology::point_difference_type extent;
    extent[0] = extent[1] = 50.0;

    circle_graph_layout(g, get(vertex_position, g), 25.0);

    bool ok = kamada_kawai_spring_layout(g, get(vertex_position, g),
        get(edge_weight, g), topology, side_length(50.0), kamada_kawai_done());
    BOOST_TEST(ok);

    std::cout << "Triangular layout (Kamada-Kawai).\n";
    print_graph_layout(g, get(vertex_position, g), square_topology<>(50.));

    dump_graph_layout("triangular-kk", g, get(vertex_position, g));

    rectangle_topology<> rect_top(gen, -25, -25, 25, 25);
    random_graph_layout(g, get(vertex_position, g), rect_top);

    dump_graph_layout("random", g, get(vertex_position, g));

    std::vector< Topology::point_difference_type > displacements(
        num_vertices(g));
    fruchterman_reingold_force_directed_layout(g, get(vertex_position, g),
        topology,
        attractive_force(square_distance_attractive_force())
            .cooling(linear_cooling< double >(100)));

    std::cout << "Triangular layout (Fruchterman-Reingold).\n";
    print_graph_layout(g, get(vertex_position, g), square_topology<>(50.));

    dump_graph_layout("triangular-fr", g, get(vertex_position, g));
}

template < typename Graph > void test_disconnected(Graph*)
{
    enum
    {
        A,
        B,
        C,
        D,
        E,
        F,
        G,
        H
    };
    simple_edge triangular_edges[13] = { { A, B }, { B, C }, { C, A }, { D, E },
        { E, F }, { F, G }, { G, H }, { H, D }, { D, F }, { F, H }, { H, E },
        { E, G }, { G, D } };

    Graph g(&triangular_edges[0], &triangular_edges[13], 8);

    typedef typename graph_traits< Graph >::edge_iterator edge_iterator;
    typedef typename graph_traits< Graph >::vertex_iterator vertex_iterator;

    vertex_iterator vi, vi_end;
    int i = 0;
    for (boost::tie(vi, vi_end) = vertices(g); vi != vi_end; ++vi)
        put(vertex_index, g, *vi, i++);

    edge_iterator ei, ei_end;
    for (boost::tie(ei, ei_end) = edges(g); ei != ei_end; ++ei)
    {
        put(edge_weight, g, *ei, 1.0);
        std::cerr << "(" << (char)(get(vertex_index, g, source(*ei, g)) + 'A')
                  << ", " << (char)(get(vertex_index, g, target(*ei, g)) + 'A')
                  << ") ";
    }
    std::cerr << std::endl;

    circle_graph_layout(g, get(vertex_position, g), 25.0);

    bool ok = kamada_kawai_spring_layout(g, get(vertex_position, g),
        get(edge_weight, g), square_topology<>(50.0), side_length(50.0),
        kamada_kawai_done());
    BOOST_TEST(!ok);

    minstd_rand gen(42);
    rectangle_topology<> rect_top(gen, -25, -25, 25, 25);
    random_graph_layout(g, get(vertex_position, g), rect_top);

    typedef square_topology<> Topology;
    Topology topology(gen, 50.0);
    std::vector< Topology::point_difference_type > displacements(
        num_vertices(g));
    fruchterman_reingold_force_directed_layout(g, get(vertex_position, g),
        topology,
        attractive_force(square_distance_attractive_force())
            .cooling(linear_cooling< double >(50)));

    std::cout << "Disconnected layout (Fruchterman-Reingold).\n";
    print_graph_layout(g, get(vertex_position, g), square_topology<>(50.));

    dump_graph_layout("disconnected-fr", g, get(vertex_position, g));
}

int main(int, char*[])
{
    typedef adjacency_list< listS, listS, undirectedS,
        // Vertex properties
        property< vertex_index_t, int, property< vertex_position_t, point > >,
        // Edge properties
        property< edge_weight_t, double > >
        Graph;

    test_circle_layout((Graph*)0, 5);
    test_cube((Graph*)0);
    test_triangular((Graph*)0);
    test_disconnected((Graph*)0);
    test_scale_graph_maps_bounding_box();
    test_scale_graph_single_vertex();
    test_scale_graph_zero_extent_axis();
    test_scale_graph_hidden_vertices();
    test_scale_empty_filtered_graph();
    return boost::report_errors();
}
