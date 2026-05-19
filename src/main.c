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
    buffer = loadFile("../tests/test_all_errors.c");
    tokens = tokenize(buffer);
    parse(tokens);
    free(buffer);
    return 0;
}