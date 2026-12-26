#!/bin/sh
# Builds the library for this PC and checks its small parts.
set -e
cd "$(dirname "$0")"
c++ -std=c++17 -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -DENEON_HOST_TEST -Ihost -I../../src board.cpp ../../src/EneonIoT.cpp -o board -lpthread
./board
