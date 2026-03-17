#include <stdio.h>
#include <stdlib.h>

#include "lexer.h"
#include "utils.h"
#include "parser.h"

int main(void) {
    char* buffer = loadFile("testparser.c");
    Token *tokens = tokenize(buffer);
    showTokenNames(tokens);
    free(buffer);
    parse(tokens);
}