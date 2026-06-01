#include <stdio.h>
#include <stdlib.h>

#include "ad.h"
#include "lexer.h"
#include "utils.h"
#include "parser.h"
#include "vm.h"

int main(void) {
    char* buffer;
    Token *tokens;

    buffer = loadFile("../tests/testgc.c");
    tokens = tokenize(buffer);

    pushDomain();
    vmInit();

    parse(tokens);

    dropDomain();

    free(buffer);
    return 0;
}