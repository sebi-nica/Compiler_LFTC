cmake_minimum_required(VERSION 4.1)
project(LTFC_lab2 C)

set(CMAKE_C_STANDARD 11)

add_executable(LTFC_lab2 main.c lexer.c utils.c
        parser.c)
