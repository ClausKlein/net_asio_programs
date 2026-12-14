//
// base64encode.cpp
//
// This sample demonstrates the Base64Encoder and StreamCopier classes.
//
// Copyright (c) 2004-2006, Applied Informatics Software Engineering GmbH.
// and Contributors.
//
// SPDX-License-Identifier:	BSL-1.0
//

#include "Poco/Base64Encoder.h"
#include "Poco/StreamCopier.h"

import std;

auto main(int argc, char** argv) -> int
{
  if (argc < 2)
  {
    std::println(std::cerr,
        "usage: {}: <input_file> <output_file>\n"
        "       read <input_file>, base64-encode it and write the result to <output_file>\n"
        "       read from stdin if <input_file> is '-', decode it and write the result to stdout",
        *argv);
    return 1;
  }

  const std::span args{argv, static_cast< std::size_t >(argc)};

  if (args[1] == std::string("-"))
  {
    Poco::Base64Encoder encoder(std::cout);
    Poco::StreamCopier::copyStream(std::cin, encoder);
  }
  else
  {
    std::ifstream istr(args[1], std::ios::binary);
    if (!istr)
    {
      std::println(std::cerr, "cannot open input file: {}", args[1]);
      return 2;
    }

    std::ofstream ostr(args[2]);
    if (!ostr)
    {
      std::println(std::cerr, "cannot open output file: {}", args[2]);
      return 3;
    }

    Poco::Base64Encoder encoder(ostr);
    Poco::StreamCopier::copyStream(istr, encoder);

    if (!ostr)
    {
      std::println(std::cerr, "error writing output file: {}", args[2]);
      return 4;
    }
  }

  return 0;
}
