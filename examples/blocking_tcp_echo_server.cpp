//
// blocking_tcp_echo_server.cpp
// ~~~~~~~~~~~~~~~~~~~~~~~~~~~~
//
// Copyright (c) 2003-2024 Christopher M. Kohlhoff (chris at kohlhoff dot com)
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//
// Moderniced from Claus Klein and ChatGPT

#include <boost/asio/buffer.hpp>
#include <boost/asio/error.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/write.hpp>
#include <boost/system/system_error.hpp>

#include <array>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <thread>
#include <utility>

using boost::asio::ip::tcp;

namespace
{

constexpr size_t max_length{1024};

void session(tcp::socket sock)
{
  try
  {
    for (;;)
    {
      std::array< char, max_length > data{};

      boost::system::error_code error;
      size_t const length = sock.read_some(boost::asio::buffer(data), error);
      if (error == boost::asio::stream_errc::eof)
      {
        break;  // Connection closed cleanly by peer.
      }
      if (error)
      {
        throw boost::system::system_error(error);  // Some other error.
      }

      boost::asio::write(sock, boost::asio::buffer(data, length));
    }
  }
  catch (std::exception& e)
  {
    std::cerr << "Exception in thread: " << e.what() << "\n";
  }
}

void server(boost::asio::io_context& io_context, short port)
{
  tcp::acceptor a(io_context, tcp::endpoint(tcp::v4(), port));
  for (;;)
  {
    tcp::socket sock(io_context);
    a.accept(sock);
    std::thread(session, std::move(sock)).detach();
  }
}

}  // namespace

auto main(int argc, char* argv[]) -> int
{
  try
  {
    if (argc != 2)
    {
      std::cerr << "Usage: blocking_tcp_echo_server <port>\n";
      return EXIT_FAILURE;
    }

    boost::asio::io_context io_context;

    server(io_context, static_cast< short >(std::strtol(argv[1], nullptr, 10)));
  }
  catch (std::exception& e)
  {
    std::cerr << "Exception: " << e.what() << "\n";
  }

  return EXIT_SUCCESS;
}
