/***
 * async_tcp_echo_client.cpp
 * ~~~~~~~~~~~~~~~~~~~~~~~~~
 *
 * Copyright (c) 2003-2024 Christopher M. Kohlhoff (chris at kohlhoff dot com)
 *
 * Distributed under the Boost Software License, Version 1.0. (See accompanying
 * file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
 *
 * Moderniced from Claus Klein and ChatGPT
 ***/

#include <fmt/format.h>

#include <atomic>
#include <boost/algorithm/string/trim.hpp>
#include <boost/asio.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/system/error_code.hpp>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <exception>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include "rrcp/rrcp_helper.hpp"

using boost::asio::ip::tcp;
using namespace std::chrono_literals;
using message_queue = std::deque< std::string >;

using namespace rrcp;

constexpr size_t MAX_LENGTH = 65432;
constexpr auto TIMEOUT_DURATION = 1s;

class asynchronous_tcp_client : public std::enable_shared_from_this< asynchronous_tcp_client >
{
 public:
  asynchronous_tcp_client(boost::asio::io_context& io_context, const std::string& host, const std::string& port)
  : io_context_(io_context), resolver_(io_context), socket_(io_context), timer_(io_context)
  {
    resolver_.async_resolve(host, port,
        [this](boost::system::error_code ec, const tcp::resolver::results_type& results) -> void
        {
          if (!ec)
          {
            boost::asio::async_connect(socket_, results,
                [this](boost::system::error_code ec, const tcp::endpoint&) -> void
                {
                  if (!ec)
                  {
                    fmt::print(stderr, "Connected to server.\n");
                    connected_ = true;
                    do_read();
                  }
                  else
                  {
                    // There are no more endpoints to try. Shut down the client.
                    stop();
                  }
                });
          }
        });
  }

  // This function write the message into the msg queue and starts the write actor
  void write(const std::string& message)
  {
    while (!connected_)
    {
      if (stopped_)
      {
        return;
      }
      fmt::print(stderr, "Client is not connected yet.\n");
      std::this_thread::sleep_for(TIMEOUT_DURATION);  // NOLINT(misc-include-cleaner)
    }

    boost::asio::post(io_context_,
        [this, message]() -> void
        {
          bool const write_in_progress{!write_msgs_.empty()};
          write_msgs_.push_back(message);
          if (!write_in_progress)
          {
            do_write();
          }
        });
  }

  // This function terminates all the actors to shut down the connection. It
  // may be called by the user of the client class, or by the class itself in
  // response to graceful termination or an unrecoverable error.
  void stop()
  {
    if (stopped_)
    {
      return;
    }
    boost::asio::post(io_context_,
        [this, self = shared_from_this()]() -> void
        {
          stopped_ = true;
          connected_ = false;
          boost::system::error_code ignored_error;
          socket_.close(ignored_error);
          timer_.cancel();
        });
  }

 private:
  void do_write()
  {
    auto self(shared_from_this());
    boost::asio::async_write(socket_, boost::asio::buffer(write_msgs_.front()),
        [this, self](boost::system::error_code ec, std::size_t /*length*/) -> void
        {
          if (!ec)
          {
            fmt::print(stderr, "Message sent.\n");
            write_msgs_.pop_front();
            if (!write_msgs_.empty())
            {
              do_write();
            }
          }
          else
          {
            // There are no more endpoints to try. Shut down the client.
            stop();
          }
        });
  }

  void do_read()
  {
    if (stopped_)
    {
      return;
    }

    auto self(shared_from_this());

    if (!connected_)
    {
      timer_.expires_after(TIMEOUT_DURATION);
      timer_.async_wait(
          [this, self](const boost::system::error_code& ec) -> void
          {
            if (!ec)
            {
              fmt::print(stderr, "Error: Read operation timed out.\n");
              stop();
            }
          });
    }

    boost::asio::async_read_until(socket_, boost::asio::dynamic_buffer(data_), STOP,
        [this, self](boost::system::error_code ec, std::size_t length) -> void
        {
          timer_.cancel();
          if (!ec)
          {
            std::string response = esc2char(data_.substr(1, length));  // NOTE: w/o START!

            // NOTE: data_.erase(0, length); is used instead of data_.clear() because:

            // - Partial Data Handling: The async_read_until() function reads
            //   data up to the delimiter (STOP) but doesn’t guarantee it consumes
            //   all the data in the socket.
            //   There might be extra data left in the buffer after the delimiter!

            // - Efficient Buffer Management: By erasing only the portion of the
            //   string that has been processed (length), we keep any remaining
            //   data intact for future reads instead of discarding it.
            data_.erase(0, length);

            fmt::print("Response is: {}\n", response);
            do_read();
          }
          else
          {
            // There are no more endpoints to try. Shut down the client.
            stop();
          }
        });
  }

  boost::asio::io_context& io_context_;
  tcp::resolver resolver_;
  tcp::socket socket_;
  boost::asio::steady_timer timer_;
  std::string data_;
  message_queue write_msgs_;
  std::atomic< bool > connected_{false};
  std::atomic< bool > stopped_{false};
};

// NOLINTNEXTLINE(bugprone-exception-escape)
auto main(int argc, char* argv[]) -> int
{
  if (argc < 3)
  {
    fmt::print(stderr, "Usage: {} <host> <port> [input_file]\n", argv[0]);  // NOLINT
    return EXIT_FAILURE;
  }

  std::ifstream file;  // persistent file object (if used)
  std::istream* input_str = &std::cin;  // pointer to chosen input stream

  if (argc == 4)
  {
    file.open(argv[3]);  // NOLINT
    if (!file)
    {
      fmt::print(stderr, "cannot open input file: {}\n", argv[3]);  // NOLINT
      return 2;
    }
    input_str = &file;
  }

  try
  {
    boost::asio::io_context io_context;

    auto client = std::make_shared< asynchronous_tcp_client >(io_context, argv[1], argv[2]);

    std::thread io_thread([&io_context]() -> void { io_context.run(); });

    for (std::string line; std::getline(*input_str, line); fmt::print(stderr, "Enter command: "))
    {
      const std::string::size_type sz = line.find("//");
      if ((sz != std::string::npos))
      {
        line.resize(sz);  // NOTE: w/o c++ comments
      }

      boost::trim(line);
      if (line.empty())
      {
        continue;
      }

      std::string command = char2esc(line);
      command.insert(0, 1, START);
      command += STOP;

      client->write(command);
    }
    std::this_thread::sleep_for(TIMEOUT_DURATION);

    client->stop();
    io_thread.join();
  }
  catch (std::exception& e)
  {
    fmt::print(stderr, "Exception: {}\n", e.what());
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
