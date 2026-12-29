//=======================================================================
// Copyright 2026 Arnaud Becheler
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)
//=======================================================================

// Characterization tests for <boost/graph/exception.hpp>: the class
// hierarchy, the exception specifications and the presence of a message.
// The wording of the messages is not part of the interface and is not tested.

#include <boost/graph/exception.hpp>

#include <boost/core/lightweight_test.hpp>

#include <exception>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

// Throws a default-constructed Exception and reports whether a handler for
// Base catches it.
template < typename Exception, typename Base > bool is_caught_as()
{
    try
    {
        throw Exception();
    }
    catch (const Base&)
    {
        return true;
    }
    catch (...)
    {
    }
    return false;
}

// Reads the message through a reference to std::exception, as a generic
// handler does.
std::string message_of(const std::exception& e) { return e.what(); }

void test_bad_graph_keeps_its_argument()
{
    boost::bad_graph e("some reason");
    BOOST_TEST_EQ(message_of(e), "some reason");
}

// An exception of the bad_graph family has a message and is caught as
// bad_graph, std::invalid_argument and std::exception.
template < typename Exception > void check_bad_graph()
{
    BOOST_TEST(!message_of(Exception()).empty());

    BOOST_TEST((is_caught_as< Exception, boost::bad_graph >()));
    BOOST_TEST((is_caught_as< Exception, std::invalid_argument >()));
    BOOST_TEST((is_caught_as< Exception, std::exception >()));
    BOOST_TEST(!(is_caught_as< Exception, boost::graph_exception >()));
}

void test_bad_graph_family()
{
    check_bad_graph< boost::not_a_dag >();
    check_bad_graph< boost::negative_edge >();
    check_bad_graph< boost::negative_cycle >();
    check_bad_graph< boost::not_connected >();
    check_bad_graph< boost::not_complete >();
}

// graph_exception is an abstract base: it leaves what() to the derived types.
void test_graph_exception_is_abstract()
{
    BOOST_TEST(std::is_abstract< boost::graph_exception >::value);
    BOOST_TEST((std::is_base_of< std::exception,
        boost::graph_exception >::value));
}

// The message of bad_parallel_edge names both endpoints, and asking for it
// again gives the same text.
void test_bad_parallel_edge()
{
    const boost::bad_parallel_edge e("first", "second");
    BOOST_TEST_EQ(e.from, "first");
    BOOST_TEST_EQ(e.to, "second");

    const std::string message = message_of(e);
    BOOST_TEST(message.find("first") != std::string::npos);
    BOOST_TEST(message.find("second") != std::string::npos);
    BOOST_TEST_EQ(message_of(e), message);
}

void test_bad_parallel_edge_is_caught_as_its_bases()
{
    try
    {
        throw boost::bad_parallel_edge("first", "second");
    }
    catch (const boost::graph_exception& e)
    {
        BOOST_TEST(!message_of(e).empty());
    }

    BOOST_TEST_THROWS(throw boost::bad_parallel_edge("first", "second"),
        std::exception);
}

// A read_graphviz direction error has a message and is caught as
// graph_exception and std::exception, but not as bad_graph.
template < typename Exception > void check_direction_error()
{
    BOOST_TEST(!message_of(Exception()).empty());

    BOOST_TEST((is_caught_as< Exception, boost::graph_exception >()));
    BOOST_TEST((is_caught_as< Exception, std::exception >()));
    BOOST_TEST(!(is_caught_as< Exception, boost::bad_graph >()));
}

void test_direction_errors()
{
    check_direction_error< boost::directed_graph_error >();
    check_direction_error< boost::undirected_graph_error >();

    // The two errors are distinct types with distinct messages.
    BOOST_TEST(!(is_caught_as< boost::directed_graph_error,
        boost::undirected_graph_error >()));
    BOOST_TEST(!(is_caught_as< boost::undirected_graph_error,
        boost::directed_graph_error >()));
    BOOST_TEST_NE(message_of(boost::directed_graph_error()),
        message_of(boost::undirected_graph_error()));
}

// Destroying an exception never throws.
template < typename Exception > void check_destructor_does_not_throw()
{
    BOOST_TEST(std::is_nothrow_destructible< Exception >::value);
}

// Asking for the message never throws. Only checked for the types whose
// what() is declared in exception.hpp: the bad_graph family inherits the one
// of the standard library.
template < typename Exception > void check_what_does_not_throw()
{
    BOOST_TEST(noexcept(std::declval< const Exception& >().what()));
}

void test_exception_specifications()
{
    check_destructor_does_not_throw< boost::bad_graph >();
    check_destructor_does_not_throw< boost::not_a_dag >();
    check_destructor_does_not_throw< boost::negative_edge >();
    check_destructor_does_not_throw< boost::negative_cycle >();
    check_destructor_does_not_throw< boost::not_connected >();
    check_destructor_does_not_throw< boost::not_complete >();
    check_destructor_does_not_throw< boost::graph_exception >();
    check_destructor_does_not_throw< boost::bad_parallel_edge >();
    check_destructor_does_not_throw< boost::directed_graph_error >();
    check_destructor_does_not_throw< boost::undirected_graph_error >();

    check_what_does_not_throw< boost::graph_exception >();
    check_what_does_not_throw< boost::bad_parallel_edge >();
    check_what_does_not_throw< boost::directed_graph_error >();
    check_what_does_not_throw< boost::undirected_graph_error >();
}

int main()
{
    test_bad_graph_keeps_its_argument();
    test_bad_graph_family();
    test_graph_exception_is_abstract();
    test_bad_parallel_edge();
    test_bad_parallel_edge_is_caught_as_its_bases();
    test_direction_errors();
    test_exception_specifications();
    return boost::report_errors();
}
