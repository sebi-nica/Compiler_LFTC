#include <stdio.h>
#include <stdlib.h>

#include "lexer.h"
#include "utils.h"

int main(void) {
    char* buffer = loadFile("testlex.c");
    Token *tokens = tokenize(buffer);
    showTokenNames(tokens);
    free(buffer);
}