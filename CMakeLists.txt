cmake_minimum_required(VERSION 4.1)
project(LTFC_lab2 C)

set(CMAKE_C_STANDARD 11)

include_directories(include)

add_executable(LTFC_lab2 src/main.c src/lexer.c src/utils.c
        src/parser.c src/ad.c src/at.c src/vm.c src/gc.c)
