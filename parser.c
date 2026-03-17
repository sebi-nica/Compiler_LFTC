#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdbool.h>

#include "parser.h"

Token *iTk;
Token *consumedTk;

bool unit();
bool structDef();
bool varDef();
bool typeBase();
bool arrayDecl();
bool fnDef();
bool fnParam();
bool stm();
bool stmCompound();
bool expr();
bool exprAssign();
bool exprOr();
bool exprOrPrim();
bool exprAnd();
bool exprAndPrim();
bool exprEq();
bool exprEqPrim();
bool exprRel();
bool exprRelPrim();
bool exprAdd();
bool exprAddPrim();
bool exprMul();
bool exprMulPrim();
bool exprCast();
bool exprUnary();
bool exprPostfix();
bool exprPostfixPrim();
bool exprPrimary();

void tkerr(const char *fmt,...){
    fprintf(stderr,"error in line %d: ",iTk->line);
    va_list va;
    va_start(va,fmt);
    vfprintf(stderr,fmt,va);
    va_end(va);
    fprintf(stderr,"\n");
    exit(EXIT_FAILURE);
}

bool consume(int code){
    if(iTk->code==code){
        consumedTk=iTk;
        iTk=iTk->next;
        return true;
    }
    return false;
}

bool typeBase(){
    if(consume(TYPE_INT)) return true;
    if(consume(TYPE_DOUBLE)) return true;
    if(consume(TYPE_CHAR)) return true;
    if(consume(STRUCT)){
        if(consume(ID)) return true;
    }
    return false;
}

bool arrayDecl() {
    Token *start = iTk;
    if (consume(LBRACKET)) {
        consume(INT);
        if (consume(RBRACKET)) return true;
        else tkerr("lipseste ] din declaratia tabloului");
    }
    iTk = start;
    return false;
}

bool varDef() {
    Token *start = iTk;
    if (typeBase()) {
        if (consume(ID)) {
            arrayDecl();
            if (consume(SEMICOLON)) return true;
            else tkerr("lipseste ; din declaratia variabilei");
        }
    }
    iTk = start;
    return false;
}

bool structDef() {
    Token *start = iTk;
    if (consume(STRUCT)) {
        if (consume(ID)) {
            if (consume(LACC)) {
                while (varDef()) {}
                if (consume(RACC)) {
                    if (consume(SEMICOLON)) return true;
                    else tkerr("lipseste ; la finalul declaratiei struct");
                } else tkerr("lipseste } din declaratia struct");
            }
        }
    }
    iTk = start;
    return false;
}

bool fnParam() {
    Token *start = iTk;
    if (typeBase()) {
        if (consume(ID)) {
            arrayDecl();
            return true;
        } else tkerr("lipseste identificatorul parametrului");
    }
    iTk = start;
    return false;
}

bool fnDef() {
    Token *start = iTk;
    if (typeBase() || consume(VOID)) {
        if (consume(ID)) {
            if (consume(LPAR)) {
                if (fnParam()) {
                    while (consume(COMMA)) {
                        if (!fnParam()) tkerr("lipseste parametrul dupa virgula");
                    }
                }
                if (consume(RPAR)) {
                    if (stmCompound()) return true;
                    else tkerr("lipseste corpul functiei");
                } else tkerr("lipseste ) in declaratia functiei");
            }
        }
    }
    iTk = start;
    return false;
}

bool stmCompound() {
    Token *start = iTk;
    if (consume(LACC)) {
        while (varDef() || stm()) {}
        if (consume(RACC)) return true;
        else tkerr("lipseste } din instructiunea compusa");
    }
    iTk = start;
    return false;
}

bool stm() {
    Token *start = iTk;
    if (stmCompound()) return true;

    if (consume(IF)) {
        if (consume(LPAR)) {
            if (expr()) {
                if (consume(RPAR)) {
                    if (stm()) {
                        if (consume(ELSE)) {
                            if (!stm()) tkerr("lipseste instructiunea dupa else");
                        }
                        return true;
                    } else tkerr("lipseste instructiunea dupa if");
                } else tkerr("lipseste ) dupa conditia if");
            } else tkerr("conditie invalida pentru if");
        } else tkerr("lipseste ( dupa if");
    }
    iTk = start;

    if (consume(WHILE)) {
        if (consume(LPAR)) {
            if (expr()) {
                if (consume(RPAR)) {
                    if (stm()) return true;
                    else tkerr("lipseste instructiunea din while");
                } else tkerr("lipseste ) dupa conditia while");
            } else tkerr("conditie invalida pentru while");
        } else tkerr("lipseste ( dupa while");
    }
    iTk = start;

    if (consume(RETURN)) {
        expr();
        if (consume(SEMICOLON)) return true;
        else tkerr("lipseste ; dupa return");
    }
    iTk = start;

    if (expr()) {
        if (consume(SEMICOLON)) return true;
        else tkerr("lipseste ; dupa expresie");
    }
    iTk = start;

    if (consume(SEMICOLON)) return true;

    return false;
}

bool expr() {
    return exprAssign();
}

bool exprAssign() {
    Token *start = iTk;
    if (exprUnary()) {
        if (consume(ASSIGN)) {
            if (exprAssign()) return true;
            else tkerr("lipseste expresia dupa =");
        }
    }
    iTk = start;
    if (exprOr()) return true;

    iTk = start;
    return false;
}

bool exprOr() {
    Token *start = iTk;
    if (exprAnd()) {
        if (exprOrPrim()) return true;
    }
    iTk = start;
    return false;
}

bool exprOrPrim() {
    if (consume(OR)) {
        if (exprAnd()) {
            if (exprOrPrim()) return true;
        } else tkerr("lipseste expresia dupa ||");
    }
    return true;
}

bool exprAnd() {
    Token *start = iTk;
    if (exprEq()) {
        if (exprAndPrim()) return true;
    }
    iTk = start;
    return false;
}

bool exprAndPrim() {
    if (consume(AND)) {
        if (exprEq()) {
            if (exprAndPrim()) return true;
        } else tkerr("lipseste expresia dupa &&");
    }
    return true;
}

bool exprEq() {
    Token *start = iTk;
    if (exprRel()) {
        if (exprEqPrim()) return true;
    }
    iTk = start;
    return false;
}

bool exprEqPrim() {
    if (consume(EQUAL) || consume(NOTEQ)) {
        if (exprRel()) {
            if (exprEqPrim()) return true;
        } else tkerr("lipseste expresia dupa == sau !=");
    }
    return true;
}

bool exprRel() {
    Token *start = iTk;
    if (exprAdd()) {
        if (exprRelPrim()) return true;
    }
    iTk = start;
    return false;
}

bool exprRelPrim() {
    if (consume(LESS) || consume(LESSEQ) || consume(GREATER) || consume(GREATEREQ)) {
        if (exprAdd()) {
            if (exprRelPrim()) return true;
        } else tkerr("lipseste expresia dupa operatorul relational");
    }
    return true;
}

bool exprAdd() {
    Token *start = iTk;
    if (exprMul()) {
        if (exprAddPrim()) return true;
    }
    iTk = start;
    return false;
}

bool exprAddPrim() {
    if (consume(ADD) || consume(SUB)) {
        if (exprMul()) {
            if (exprAddPrim()) return true;
        } else tkerr("lipseste expresia dupa + sau -");
    }
    return true;
}

bool exprMul() {
    Token *start = iTk;
    if (exprCast()) {
        if (exprMulPrim()) return true;
    }
    iTk = start;
    return false;
}

bool exprMulPrim() {
    if (consume(MUL) || consume(DIV)) {
        if (exprCast()) {
            if (exprMulPrim()) return true;
        } else tkerr("lipseste expresia dupa * sau /");
    }
    return true;
}

bool exprCast() {
    Token *start = iTk;
    if (consume(LPAR)) {
        if (typeBase()) {
            arrayDecl();
            if (consume(RPAR)) {
                if (exprCast()) return true;
                else tkerr("lipseste expresia dupa cast");
            } else tkerr("lipseste ) de la cast");
        }
    }
    iTk = start;
    if (exprUnary()) return true;

    iTk = start;
    return false;
}

bool exprUnary() {
    Token *start = iTk;
    if (consume(SUB) || consume(NOT)) {
        if (exprUnary()) return true;
        else tkerr("lipseste expresia dupa operator unar");
    }
    iTk = start;
    if (exprPostfix()) return true;

    iTk = start;
    return false;
}

bool exprPostfix() {
    Token *start = iTk;
    if (exprPrimary()) {
        if (exprPostfixPrim()) return true;
    }
    iTk = start;
    return false;
}

bool exprPostfixPrim() {
    if (consume(LBRACKET)) {
        if (expr()) {
            if (consume(RBRACKET)) {
                if (exprPostfixPrim()) return true;
            } else tkerr("lipseste ] la indexare");
        } else tkerr("lipseste expresia intre []");
    }
    if (consume(DOT)) {
        if (consume(ID)) {
            if (exprPostfixPrim()) return true;
        } else tkerr("lipseste campul dupa .");
    }
    return true;
}

bool exprPrimary() {
    Token *start = iTk;
    if (consume(ID)) {
        if (consume(LPAR)) {
            if (expr()) {
                while (consume(COMMA)) {
                    if (!expr()) tkerr("lipseste expresia dupa , in apelul de functie");
                }
            }
            if (consume(RPAR)) return true;
            else tkerr("lipseste ) in apelul de functie");
        }
        return true;
    }
    if (consume(INT) || consume(DOUBLE) || consume(CHAR) || consume(STRING)) return true;

    if (consume(LPAR)) {
        if (expr()) {
            if (consume(RPAR)) return true;
            else tkerr("lipseste ) dupa expresie");
        } else tkerr("expresie invalida dupa (");
    }

    iTk = start;
    return false;
}

bool unit() {
    for (;;) {
        if (structDef()) {}
        else if (fnDef()) {}
        else if (varDef()) {}
        else break;
    }
    if (consume(END)) {
        return true;
    }
    return false;
}

void parse(Token *tokens) {
    iTk = tokens;
    if (!unit()) tkerr("eroare de sintaxa");
    printf("syntax ok");
}