#include <stdlib.h>

#include "lexer.h"
#include "utils.h"
#include "parser.h"
#include "ad.h"

int main(void) {
    char* buffer;
    Token *tokens;

    //lexer
    buffer = loadFile("../tests/testfile.c");
    tokens = tokenize(buffer);
    showTokenNames(tokens);

    parse(tokens);

    free(buffer);
}