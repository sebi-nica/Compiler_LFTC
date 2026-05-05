#include <stdio.h>
#include <stdlib.h>

#include "ad.h"
#include "lexer.h"
#include "utils.h"
#include "parser.h"

int main(void) {
    char* buffer;
    Token *tokens;

    //lexer
    buffer = loadFile("../tests/testparser.c");
    tokens = tokenize(buffer);
    //showTokenNames(tokens);
    parse(tokens);
    free(buffer);
    return 0;
}