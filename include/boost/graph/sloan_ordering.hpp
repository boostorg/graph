//
//=======================================================================
// Copyright 2002 Marc Wintermantel (wintermantel@even-ag.ch)
// ETH Zurich, Center of Structure Technologies
// (https://web.archive.org/web/20050307090307/http://www.structures.ethz.ch/)
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//=======================================================================
//

#ifndef BOOST_GRAPH_SLOAN_HPP
#define BOOST_GRAPH_SLOAN_HPP

#define WEIGHT1 1 // default weight for the distance in the Sloan algorithm
#define WEIGHT2 2 // default weight for the degree in the Sloan algorithm

#include <boost/config.hpp>
#include <vector>
#include <queue>
#include <algorithm>
#include <limits>
#include <boost/pending/queue.hpp>
#include <boost/graph/graph_traits.hpp>
#include <boost/graph/breadth_first_search.hpp>
#include <boost/graph/depth_first_search.hpp>
#include <boost/graph/properties.hpp>
#include <boost/pending/indirect_cmp.hpp>
#include <boost/property_map/property_map.hpp>
#include <boost/graph/visitors.hpp>
#include <boost/graph/adjacency_list.hpp>
#include <boost/graph/cuthill_mckee_ordering.hpp>

////////////////////////////////////////////////////////////
//
// Sloan-Algorithm for graph reordering
//(optimizes profile and wavefront, not primarily bandwidth)
//
////////////////////////////////////////////////////////////

namespace boost
{

namespace graph
{
    namespace sloan_detail
    {

        // Storage shared by the breadth-first searches of the Sloan
        // algorithm, allocated once for the whole graph: the distance of each
        // vertex to the root of the last search, and the queue of the search.
        template < class Graph > struct sloan_workspace
        {
            using vertex_descriptor
                = typename graph_traits< Graph >::vertex_descriptor;
            using size_type
                = typename graph_traits< Graph >::vertices_size_type;
            using distance_map = iterator_property_map<
                typename std::vector< size_type >::iterator,
                typename property_map< Graph, vertex_index_t >::const_type,
                size_type, size_type& >;

            explicit sloan_workspace(Graph& g)
            : dist(num_vertices(g), 0)
            , dist_map(dist.begin(), get(vertex_index, g))
            {
            }

            // dist_map points into dist
            sloan_workspace(const sloan_workspace&) = delete;
            sloan_workspace& operator=(const sloan_workspace&) = delete;

            std::vector< size_type > dist;
            distance_map dist_map;
            boost::queue< vertex_descriptor > queue;
        };

        // Breadth-first search from root. The vertices in [first, last) must
        // include every vertex the search can reach: they are made white and
        // their distance is reset to 0 before the search, which records in
        // ws.dist the distance to root of each vertex it reaches. The
        // vertices outside the range are left untouched.
        template < class Graph, class VertexIterator, class ColorMap >
        void sloan_range_distances(Graph& G, VertexIterator first,
            VertexIterator last,
            typename graph_traits< Graph >::vertex_descriptor root,
            ColorMap color, sloan_workspace< Graph >& ws)
        {
            using ColorValue = typename property_traits< ColorMap >::value_type;
            using Color = color_traits< ColorValue >;

            for (VertexIterator ui = first; ui != last; ++ui)
            {
                put(ws.dist_map, *ui, 0);
                put(color, *ui, Color::white());
            }
            breadth_first_visit(G, root, ws.queue,
                make_bfs_visitor(record_distances(ws.dist_map, on_tree_edge())),
                color);
        }

        // Depth of a rooted level structure: the largest distance among the
        // vertices in [first, last).
        template < class VertexIterator, class Distance, class IndexMap >
        typename Distance::value_type sloan_range_depth(VertexIterator first,
            VertexIterator last, const Distance& dist, IndexMap index_map)
        {
            using value_type = typename Distance::value_type;

            value_type depth = 0;
            for (VertexIterator ui = first; ui != last; ++ui)
            {
                const value_type d = dist[get(index_map, *ui)];
                if (d > depth)
                {
                    depth = d;
                }
            }
            return depth;
        }

        // Width of a rooted level structure of the given depth: the largest
        // number of vertices in [first, last) sharing one distance.
        template < class VertexIterator, class Distance, class IndexMap >
        typename Distance::value_type sloan_range_max_width(
            VertexIterator first, VertexIterator last, const Distance& dist,
            IndexMap index_map, typename Distance::value_type depth)
        {
            using value_type = typename Distance::value_type;

            std::vector< value_type > width(depth + 1, 0);
            value_type max_width = 0;
            for (VertexIterator ui = first; ui != last; ++ui)
            {
                const value_type w = ++width[dist[get(index_map, *ui)]];
                if (w > max_width)
                {
                    max_width = w;
                }
            }
            return max_width;
        }

        /////////////////////////////////////////////////////////////////////
        // Finds a good start and end vertex for the Sloan algorithm among the
        // vertices in [first, last), which hold one or more whole connected
        // components. Only these vertices are scanned, searched and
        // measured. The start vertex is returned in s and the end vertex is
        // the return value.
        /////////////////////////////////////////////////////////////////////
        template < class Graph, class VertexIterator, class ColorMap,
            class DegreeMap >
        typename graph_traits< Graph >::vertex_descriptor
        sloan_component_start_end_vertices(Graph& G, VertexIterator first,
            VertexIterator last,
            typename graph_traits< Graph >::vertex_descriptor& s,
            ColorMap color, DegreeMap degree, sloan_workspace< Graph >& ws)
        {
            typedef typename property_traits< DegreeMap >::value_type Degree;
            typedef typename graph_traits< Graph >::vertex_descriptor Vertex;
            typedef
                typename graph_traits< Graph >::vertices_size_type size_type;

            s = *first;
            Vertex e = s;
            Vertex i;
            Degree my_degree = get(degree, s);
            Degree dummy;
            // depths and widths of a rooted level structure are vertex counts
            size_type h_i, h_s, w_i, w_e;
            bool new_start = true;
            Degree maximum_degree = 0;

            // The distance from the root of the last search is in dist
            const std::vector< size_type >& dist = ws.dist;

            // Creating a property_map for the indices of a vertex
            typename property_map< Graph, vertex_index_t >::type index_map
                = get(vertex_index, G);

            // Creating a priority queue
            typedef indirect_cmp< DegreeMap, std::greater< Degree > > Compare;
            Compare comp(degree);
            std::priority_queue< Vertex, std::vector< Vertex >, Compare >
                degree_queue(comp);

            // step 1
            // Scan for the vertex with the smallest degree and the maximum
            // degree
            for (VertexIterator ui = first; ui != last; ++ui)
            {
                dummy = get(degree, *ui);

                if (dummy < my_degree)
                {
                    my_degree = dummy;
                    s = *ui;
                }

                if (dummy > maximum_degree)
                {
                    maximum_degree = dummy;
                }
            }
            // end 1

            do
            {
                // Setting the loop repetition status to false
                new_start = false;

                // step 2
                // generating the RLS (rooted level structure)
                sloan_range_distances(G, first, last, s, color, ws);

                // end 2

                // step 3
                // calculating the depth of the RLS
                h_s = sloan_range_depth(first, last, dist, index_map);

                // step 4
                // pushing one node of each degree in an ascending manner into
                // degree_queue
                // one entry per degree in [0, maximum_degree]
                std::vector< bool > shrink_trace(maximum_degree + 1, false);
                for (VertexIterator ui = first; ui != last; ++ui)
                {
                    dummy = get(degree, *ui);

                    if ((dist[index_map[*ui]] == h_s) && (!shrink_trace[dummy]))
                    {
                        degree_queue.push(*ui);
                        shrink_trace[dummy] = true;
                    }
                }

                // end 3 & 4

                // step 5
                // Initializing w
                w_e = (std::numeric_limits< size_type >::max)();
                // end 5

                // step 6
                // Testing for termination
                while (!degree_queue.empty())
                {
                    i = degree_queue.top(); // getting the node with the lowest
                                            // degree from the degree queue
                    degree_queue.pop(); // erasing the node with the lowest
                                        // degree from the degree queue

                    // generating a RLS
                    sloan_range_distances(G, first, last, i, color, ws);

                    // Calculating depth and width of the rooted level
                    h_i = sloan_range_depth(first, last, dist, index_map);
                    w_i = sloan_range_max_width(
                        first, last, dist, index_map, h_i);

                    // Testing for termination
                    if ((h_i > h_s) && (w_i < w_e))
                    {
                        h_s = h_i;
                        s = i;
                        while (!degree_queue.empty())
                        {
                            degree_queue.pop();
                        }
                        new_start = true;
                    }
                    else if (w_i < w_e)
                    {
                        w_e = w_i;
                        e = i;
                    }
                }
                // end 6

            } while (new_start);

            return e;
        }

        // Records the number of the connected component of each vertex that a
        // depth-first visit discovers.
        template < class ComponentMap >
        struct sloan_component_recorder : public dfs_visitor<>
        {
            using value_type
                = typename property_traits< ComponentMap >::value_type;

            sloan_component_recorder(ComponentMap c, value_type n)
            : component(c), number(n)
            {
            }

            template < class Vertex, class Graph >
            void discover_vertex(Vertex u, const Graph&) const
            {
                put(component, u, number);
            }

            ComponentMap component;
            value_type number;
        };

        /////////////////////////////////////////////////////////////////////
        // Sloan ordering from the start vertex s with the end vertex e. The
        // vertices in [first, last) must include every vertex reachable from
        // s or e: only they are initialized, and the vertices outside the
        // range are left untouched.
        /////////////////////////////////////////////////////////////////////
        template < class Graph, class VertexIterator, class OutputIterator,
            class ColorMap, class DegreeMap, class PriorityMap, class Weight >
        OutputIterator sloan_component_ordering(Graph& g, VertexIterator first,
            VertexIterator last,
            typename graph_traits< Graph >::vertex_descriptor s,
            typename graph_traits< Graph >::vertex_descriptor e,
            OutputIterator permutation, ColorMap color, DegreeMap degree,
            PriorityMap priority, Weight W1, Weight W2,
            sloan_workspace< Graph >& ws)
        {
            // typedef typename property_traits<DegreeMap>::value_type Degree;
            typedef typename property_traits< PriorityMap >::value_type Degree;
            typedef typename property_traits< ColorMap >::value_type ColorValue;
            typedef color_traits< ColorValue > Color;
            typedef typename graph_traits< Graph >::vertex_descriptor Vertex;

            // Storing the distance from the end vertex in ws.dist
            sloan_range_distances(g, first, last, e, color, ws);

            // Sets the color and priority to their initial status
            Degree cdeg;
            for (VertexIterator ui = first; ui != last; ++ui)
            {
                put(color, *ui, Color::white());
                cdeg = get(degree, *ui) + 1;
                put(priority, *ui, W1 * get(ws.dist_map, *ui) - W2 * cdeg);
            }

            // Priority list
            typedef indirect_cmp< PriorityMap, std::greater< Degree > > Compare;
            Compare comp(priority);
            std::list< Vertex > priority_list;

            // Some more declarations
            typename graph_traits< Graph >::out_edge_iterator ei, ei_end, ei2,
                ei2_end;
            Vertex u, v, w;

            // Sets the color of the starting vertex to gray
            put(color, s, Color::green());
            priority_list.push_front(s); // Puts s into the priority_list

            while (!priority_list.empty())
            {
                // Orders the elements in the priority list in an ascending
                // manner
                priority_list.sort(comp);

                // Accesses the last element in the priority list
                u = priority_list.front();
                // Removes the last element in the priority list
                priority_list.pop_front();

                if (get(color, u) == Color::green())
                {
                    // for-loop over all out-edges of vertex u
                    for (boost::tie(ei, ei_end) = out_edges(u, g); ei != ei_end;
                         ++ei)
                    {
                        v = target(*ei, g);

                        // updates the priority
                        put(priority, v, get(priority, v) + W2);

                        // test if the vertex is inactive
                        if (get(color, v) == Color::white())
                        {
                            // giving the vertex a preactive status
                            put(color, v, Color::green());
                            // writing the vertex in the priority_queue
                            priority_list.push_front(v);
                        }
                    }
                }

                // Here starts step 8
                // Puts u to the first position in the permutation-vector
                *permutation++ = u;
                put(color, u, Color::black()); // Gives u an inactive status

                // for loop over all the adjacent vertices of u
                for (boost::tie(ei, ei_end) = out_edges(u, g); ei != ei_end;
                     ++ei)
                {

                    v = target(*ei, g);

                    if (get(color, v) == Color::green())
                    { // tests if the vertex is inactive

                        // giving the vertex an active status
                        put(color, v, Color::red());
                        // updates the priority
                        put(priority, v, get(priority, v) + W2);

                        // for loop over all adjacent vertices of v
                        for (boost::tie(ei2, ei2_end) = out_edges(v, g);
                             ei2 != ei2_end; ++ei2)
                        {
                            w = target(*ei2, g);

                            if (get(color, w) != Color::black())
                            { // tests if vertex is postactive

                                // updates the priority
                                put(priority, w, get(priority, w) + W2);

                                if (get(color, w) == Color::white())
                                {

                                    // gives the vertex a preactive status
                                    put(color, w, Color::green());
                                    // puts the vertex into the priority queue
                                    priority_list.push_front(w);

                                } // end if

                            } // end if

                        } // end for

                    } // end if

                } // end for

            } // end while

            return permutation;
        }

    } // end namespace sloan_detail
} // end namespace graph

/////////////////////////////////////////////////////////////////////////
// Function for finding a good starting node for Sloan algorithm
//
// This is to find a good starting node. "good" is in the sense
// of the ordering generated.
/////////////////////////////////////////////////////////////////////////
template < class Graph, class ColorMap, class DegreeMap >
typename graph_traits< Graph >::vertex_descriptor sloan_start_end_vertices(
    Graph& G, typename graph_traits< Graph >::vertex_descriptor& s,
    ColorMap color, DegreeMap degree)
{
    graph::sloan_detail::sloan_workspace< Graph > ws(G);
    typename graph_traits< Graph >::vertex_iterator vi, vi_end;
    boost::tie(vi, vi_end) = vertices(G);

    return graph::sloan_detail::sloan_component_start_end_vertices(
        G, vi, vi_end, s, color, degree, ws);
}

//////////////////////////////////////////////////////////////////////////
// Sloan algorithm with a given starting Vertex.
//
// This algorithm requires user to provide a starting vertex to
// compute Sloan ordering.
//////////////////////////////////////////////////////////////////////////
template < class Graph, class OutputIterator, class ColorMap, class DegreeMap,
    class PriorityMap, class Weight >
OutputIterator sloan_ordering(Graph& g,
    typename graph_traits< Graph >::vertex_descriptor s,
    typename graph_traits< Graph >::vertex_descriptor e,
    OutputIterator permutation, ColorMap color, DegreeMap degree,
    PriorityMap priority, Weight W1, Weight W2)
{
    graph::sloan_detail::sloan_workspace< Graph > ws(g);
    typename graph_traits< Graph >::vertex_iterator vi, vi_end;
    boost::tie(vi, vi_end) = vertices(g);

    return graph::sloan_detail::sloan_component_ordering(g, vi, vi_end, s, e,
        permutation, color, degree, priority, W1, W2, ws);
}

/////////////////////////////////////////////////////////////////////////////////////////
// Same algorithm as before, but without the weights given (taking default
// weights
template < class Graph, class OutputIterator, class ColorMap, class DegreeMap,
    class PriorityMap >
OutputIterator sloan_ordering(Graph& g,
    typename graph_traits< Graph >::vertex_descriptor s,
    typename graph_traits< Graph >::vertex_descriptor e,
    OutputIterator permutation, ColorMap color, DegreeMap degree,
    PriorityMap priority)
{
    return sloan_ordering(
        g, s, e, permutation, color, degree, priority, WEIGHT1, WEIGHT2);
}

//////////////////////////////////////////////////////////////////////////
// Sloan algorithm without a given starting Vertex.
//
// This algorithm finds a good starting vertex itself to
// compute Sloan-ordering.
//////////////////////////////////////////////////////////////////////////

template < class Graph, class OutputIterator, class Color, class Degree,
    class Priority, class Weight >
inline OutputIterator sloan_ordering(Graph& G, OutputIterator permutation,
    Color color, Degree degree, Priority priority, Weight W1, Weight W2)
{
    using Vertex = typename graph_traits< Graph >::vertex_descriptor;
    using size_type = typename graph_traits< Graph >::vertices_size_type;
    using ColorValue = typename property_traits< Color >::value_type;
    using ColorT = color_traits< ColorValue >;

    if (num_vertices(G) == 0)
    {
        return permutation;
    }

    // On a directed graph, a component found by following the out-edges can
    // reach vertices of another one, so only the component of the chosen
    // start vertex is ordered.
    if (is_directed(G))
    {
        Vertex s = *vertices(G).first;
        const Vertex e = sloan_start_end_vertices(G, s, color, degree);
        return sloan_ordering(
            G, s, e, permutation, color, degree, priority, W1, W2);
    }

    // Count the connected components. A connected graph, the common case,
    // is ordered as a whole, without listing the vertices of its component.
    typename graph_traits< Graph >::vertex_iterator ui, ui_end;
    for (boost::tie(ui, ui_end) = vertices(G); ui != ui_end; ++ui)
    {
        put(color, *ui, ColorT::white());
    }
    size_type num_components = 0;
    for (boost::tie(ui, ui_end) = vertices(G); ui != ui_end; ++ui)
    {
        if (get(color, *ui) == ColorT::white())
        {
            depth_first_visit(G, *ui, dfs_visitor<>(), color);
            ++num_components;
        }
    }
    if (num_components == 1)
    {
        Vertex s = *vertices(G).first;
        const Vertex e = sloan_start_end_vertices(G, s, color, degree);
        return sloan_ordering(
            G, s, e, permutation, color, degree, priority, W1, W2);
    }

    // Number the connected components in the order of their first vertex
    std::vector< size_type > component_number(num_vertices(G), 0);
    auto component_map = make_iterator_property_map(
        component_number.begin(), get(vertex_index, G));
    using Recorder = graph::sloan_detail::sloan_component_recorder<
        decltype(component_map) >;

    for (boost::tie(ui, ui_end) = vertices(G); ui != ui_end; ++ui)
    {
        put(color, *ui, ColorT::white());
    }
    size_type number = 0;
    for (boost::tie(ui, ui_end) = vertices(G); ui != ui_end; ++ui)
    {
        if (get(color, *ui) == ColorT::white())
        {
            depth_first_visit(G, *ui, Recorder(component_map, number), color);
            ++number;
        }
    }

    // List the vertices of each component in the order of vertices(G)
    std::vector< std::vector< Vertex > > components(num_components);
    for (boost::tie(ui, ui_end) = vertices(G); ui != ui_end; ++ui)
    {
        components[get(component_map, *ui)].push_back(*ui);
    }

    // Order each component with its own start and end vertex. The searches
    // share one workspace and only touch the vertices of their component.
    graph::sloan_detail::sloan_workspace< Graph > ws(G);
    for (const auto& component : components)
    {
        if (component.size() == 1)
        {
            *permutation++ = component.front();
            continue;
        }
        Vertex s = component.front();
        const Vertex e
            = graph::sloan_detail::sloan_component_start_end_vertices(
                G, component.begin(), component.end(), s, color, degree, ws);
        permutation = graph::sloan_detail::sloan_component_ordering(G,
            component.begin(), component.end(), s, e, permutation, color,
            degree, priority, W1, W2, ws);
    }

    return permutation;
}

/////////////////////////////////////////////////////////////////////////////////////////
// Same as before, but without given weights (default weights are taken instead)
template < class Graph, class OutputIterator, class Color, class Degree,
    class Priority >
inline OutputIterator sloan_ordering(Graph& G, OutputIterator permutation,
    Color color, Degree degree, Priority priority)
{
    return sloan_ordering(
        G, permutation, color, degree, priority, WEIGHT1, WEIGHT2);
}

} // namespace boost

#endif // BOOST_GRAPH_SLOAN_HPP
