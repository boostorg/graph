//=======================================================================
// Copyright (C) 2026 Arnaud Becheler
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//=======================================================================

#ifndef BOOST_GRAPH_TRIANGLE_COUNT_HPP
#define BOOST_GRAPH_TRIANGLE_COUNT_HPP

#include <boost/graph/graph_traits.hpp>
#include <boost/graph/graph_concepts.hpp>
#include <boost/graph/properties.hpp>
#include <boost/property_map/property_map.hpp>
#include <boost/concept/assert.hpp>
#include <boost/assert.hpp>
#include <boost/range/iterator_range.hpp>

#include <cstdint>

namespace boost
{
namespace graph
{

    enum sorted_orientation_t { sorted_orientation };

    namespace triangle_count_detail
    {
        // True when every adjacency list is strictly increasing and starts above its own vertex.
        template < typename Graph, typename VertexIndexMap >
        bool is_sorted_upper_triangle(const Graph& g, VertexIndexMap index_map)
        {
            BOOST_CONCEPT_ASSERT((VertexListGraphConcept< Graph >));
            BOOST_CONCEPT_ASSERT((AdjacencyGraphConcept< Graph >));
            BOOST_CONCEPT_ASSERT((ReadablePropertyMapConcept< VertexIndexMap, typename graph_traits< Graph >::vertex_descriptor >));

            for (const auto u : boost::make_iterator_range(vertices(g)))
            {
                auto ar = adjacent_vertices(u, g);
                if (ar.first == ar.second) { continue; }
                auto previous = get(index_map, *ar.first);
                // Rejects an arc to a lower index, a self-loop, and both arcs of an edge.
                if (!(get(index_map, u) < previous)) { return false; }
                for (++ar.first; ar.first != ar.second; ++ar.first)
                {
                    const auto current = get(index_map, *ar.first);
                    if (!(previous < current)) { return false; }
                    previous = current;
                }
            }
            return true;
        }

        // Unmarks u's neighbours on scope exit, even if the callback throws.
        template < typename Graph, typename MarkMap >
        struct triangle_mark_guard
        {
            const Graph& g;
            typename graph_traits< Graph >::vertex_descriptor u;
            MarkMap mark_map;

            ~triangle_mark_guard()
            {
                using mark_type = typename property_traits< MarkMap >::value_type;
                for (const auto v : boost::make_iterator_range(adjacent_vertices(u, g)))
                {
                    put(mark_map, v, mark_type(false));
                }
            }
        };
    } // namespace triangle_count_detail

    template < typename Graph, typename VertexIndexMap, typename MarkMap, typename OnTriangle >
    void for_each_triangle(
        const Graph& g,
        VertexIndexMap index_map,
        MarkMap mark_map,
        OnTriangle f)
    {
        BOOST_CONCEPT_ASSERT((VertexListGraphConcept< Graph >));
        BOOST_CONCEPT_ASSERT((IncidenceGraphConcept< Graph >));
        BOOST_CONCEPT_ASSERT((AdjacencyGraphConcept< Graph >));
        BOOST_CONCEPT_ASSERT((ReadablePropertyMapConcept< VertexIndexMap, typename graph_traits< Graph >::vertex_descriptor >));
        BOOST_CONCEPT_ASSERT((ReadWritePropertyMapConcept< MarkMap, typename graph_traits< Graph >::vertex_descriptor >));

        using vertex_descriptor = typename graph_traits< Graph >::vertex_descriptor;
        using mark_type = typename property_traits< MarkMap >::value_type;
        using mark_guard = triangle_count_detail::triangle_mark_guard< Graph, MarkMap >;

        const mark_type unmarked = mark_type(false);
        const mark_type marked = mark_type(true);

        for (const vertex_descriptor u : boost::make_iterator_range(vertices(g)))
        {
            put(mark_map, u, unmarked);
        }

        for (const vertex_descriptor u : boost::make_iterator_range(vertices(g)))
        {
            const auto du = out_degree(u, g);
            const auto iu = get(index_map, u);

            // Unmarks u's neighbours however this iteration ends.
            const mark_guard clear_marks = { g, u, mark_map };

            // Performance: marking only the neighbours preceding u spares the scan a degree lookup.
            for (const vertex_descriptor v : boost::make_iterator_range(adjacent_vertices(u, g)))
            {
                const auto dv = out_degree(v, g);
                const bool v_precedes_u = dv != du ? dv < du : get(index_map, v) < iu;
                // Performance: unconditional write, measured no slower than a branch.
                put(mark_map, v, v_precedes_u ? marked : unmarked);
            }

            for (const vertex_descriptor v : boost::make_iterator_range(adjacent_vertices(u, g)))
            {
                if (get(mark_map, v) == unmarked)
                {
                    continue;
                }
                // Unmarking v first stops the pair {v, w} being found again from w.
                put(mark_map, v, unmarked);
                for (const vertex_descriptor w : boost::make_iterator_range(adjacent_vertices(v, g)))
                {
                    if (!(get(mark_map, w) == unmarked))
                    {
                        f(u, v, w);
                    }
                }
            }
        }
    }

    template < typename Graph, typename VertexIndexMap, typename OnTriangle >
    void for_each_triangle(
        const Graph& dag,
        VertexIndexMap index_map,
        sorted_orientation_t,
        OnTriangle f)
    {
        BOOST_CONCEPT_ASSERT((VertexListGraphConcept< Graph >));
        BOOST_CONCEPT_ASSERT((AdjacencyGraphConcept< Graph >));
        BOOST_CONCEPT_ASSERT((ReadablePropertyMapConcept< VertexIndexMap, typename graph_traits< Graph >::vertex_descriptor >));
        BOOST_ASSERT(triangle_count_detail::is_sorted_upper_triangle(dag, index_map));

        using vertex_descriptor = typename graph_traits< Graph >::vertex_descriptor;

        for (const vertex_descriptor u : boost::make_iterator_range(vertices(dag)))
        {
            const auto ur = adjacent_vertices(u, dag);
            for (auto pv = ur.first; pv != ur.second; ++pv)
            {
                const vertex_descriptor v = *pv;
                // Out-neighbours of v all follow v, so start just after v.
                auto a = pv;
                ++a;
                auto br = adjacent_vertices(v, dag);
                auto b = br.first;
                while (a != ur.second && b != br.second)
                {
                    const auto x = get(index_map, *a);
                    const auto y = get(index_map, *b);
                    if (x < y)
                    {
                        ++a;
                    }
                    else if (y < x)
                    {
                        ++b;
                    }
                    else
                    {
                        f(u, v, *a);
                        ++a;
                        ++b;
                    }
                }
            }
        }
    }

    template < typename Graph, typename VertexIndexMap, typename MarkMap >
    std::uint64_t triangle_count(
        const Graph& g,
        VertexIndexMap index_map,
        MarkMap mark_map)
    {
        using vertex_descriptor = typename graph_traits< Graph >::vertex_descriptor;

        std::uint64_t total = 0;
        auto count_one = [&total](vertex_descriptor, vertex_descriptor, vertex_descriptor) { ++total; };
        for_each_triangle(g, index_map, mark_map, count_one);
        return total;
    }

    template < typename Graph, typename VertexIndexMap, typename MarkMap, typename CountMap >
    std::uint64_t triangle_count(
        const Graph& g,
        VertexIndexMap index_map,
        MarkMap mark_map,
        CountMap count_map)
    {
        BOOST_CONCEPT_ASSERT((ReadWritePropertyMapConcept< CountMap, typename graph_traits< Graph >::vertex_descriptor >));

        using vertex_descriptor = typename graph_traits< Graph >::vertex_descriptor;
        using count_type = typename property_traits< CountMap >::value_type;

        for (const vertex_descriptor u : boost::make_iterator_range(vertices(g)))
        {
            put(count_map, u, count_type(0));
        }

        std::uint64_t total = 0;
        auto count_corners = [&total, count_map](vertex_descriptor u, vertex_descriptor v, vertex_descriptor w)
        {
            ++total;
            put(count_map, u, get(count_map, u) + 1);
            put(count_map, v, get(count_map, v) + 1);
            put(count_map, w, get(count_map, w) + 1);
        };
        for_each_triangle(g, index_map, mark_map, count_corners);
        return total;
    }

    template < typename Graph, typename VertexIndexMap >
    std::uint64_t triangle_count(
        const Graph& dag,
        VertexIndexMap index_map,
        sorted_orientation_t)
    {
        using vertex_descriptor = typename graph_traits< Graph >::vertex_descriptor;

        std::uint64_t total = 0;
        auto count_one = [&total](vertex_descriptor, vertex_descriptor, vertex_descriptor) { ++total; };
        for_each_triangle(dag, index_map, sorted_orientation, count_one);
        return total;
    }

    template < typename Graph >
    std::uint64_t triangle_count(const Graph& dag, sorted_orientation_t)
    {
        auto index_map = get(vertex_index, dag);
        return triangle_count(dag, index_map, sorted_orientation);
    }

} // namespace graph
} // namespace boost

#endif // BOOST_GRAPH_TRIANGLE_COUNT_HPP
