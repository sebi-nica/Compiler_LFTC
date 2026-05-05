#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdbool.h>

#include "../include/utils.h"
#include "../include/parser.h"
#include "../include/ad.h"

Token *iTk;
Token *consumedTk;
Symbol *owner = NULL;

bool unit();
bool structDef();
bool varDef();
bool typeBase();
bool arrayDecl();
bool fnDef();
bool fnParam();
bool stm();
bool stmCompound(bool newDomain);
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

Type ret;
Symbol *crtStruct;
Symbol *crtFn;

bool typeBase(Type *t){
    t->n = -1;
    Token *start = iTk;
    if(consume(TYPE_INT)){ t->tb = TB_INT; return true; }
    if(consume(TYPE_DOUBLE)){ t->tb = TB_DOUBLE; return true; }
    if(consume(TYPE_CHAR)){ t->tb = TB_CHAR; return true; }
    if(consume(STRUCT)){
        Token *tkName = iTk;
        if(consume(ID)){
            Token *tkStructName = consumedTk;
            t->s = findSymbol(tkStructName->text);
            if(t->s && t->s->kind == SK_STRUCT){
                t->tb = TB_STRUCT;
                return true;
            }
        }
        if (consume(ID))
            tkerr("unknown struct identifier");
        tkerr("missing struct identifier");
    }
    iTk = start;
    return false;
}

bool arrayDecl(Type *t) {
    if (consume(LBRACKET)) {
        if(consume(INT)){
            t->n = consumedTk->i;
        }else{
            t->n = 0;
        }
        if (consume(RBRACKET)) return true;
        tkerr("missing ] in array declaration");
    }
    return false;
}

bool varDef() {
    Token *start = iTk;
    Type t;
    if (typeBase(&t)) {
        if (consume(ID)) {
            Token *tkName = consumedTk;
            if (arrayDecl(&t)) {
                //if (t.n == 0) tkerr("a vector variable must have a specified dimension");
            }

            if (consume(ASSIGN)) {
                if (!expr()) tkerr("missing expression");
            }

            if (consume(SEMICOLON)) {
                Symbol *var = findSymbolInDomain(symTable, tkName->text);
                if(var)tkerr("symbol reassigned: %s", tkName->text);

                var = newSymbol(tkName->text, SK_VAR);
                var->type = t;
                var->owner = owner;
                addSymbolToDomain(symTable, var);

                if (owner) {
                    switch(owner->kind) {
                        case SK_FN:
                            var->varIdx = symbolsLen(owner->fn.locals);
                            addSymbolToList(&owner->fn.locals, dupSymbol(var));
                            break;
                        case SK_STRUCT:
                            var->varIdx = typeSize(&owner->type);
                            addSymbolToList(&owner->structMembers, dupSymbol(var));
                            break;
                        default: break;
                    }
                } else {
                    var->varMem = safeAlloc(typeSize(&t));
                }
                return true;
            } else tkerr("missing ; in variable declaration");

        } else tkerr("missing variable name");
    }
    iTk = start;
    return false;
}

bool structDef() {
    Token *start = iTk;
    if (consume(STRUCT)) {
        if (consume(ID)) {
            Token *tkName = consumedTk;
            if (consume(LACC)) {
                if(findSymbolInDomain(symTable, tkName->text))tkerr("symbol reassigned: %s", tkName->text);
                Symbol *s = addSymbolToDomain(symTable, newSymbol(tkName->text, SK_STRUCT));
                s->type.tb = TB_STRUCT;
                s->type.s = s;
                s->type.n = -1;
                pushDomain();
                owner = s;

                while (varDef()) {}

                if (consume(RACC)) {
                    owner = NULL;
                    dropDomain();
                    if (consume(SEMICOLON)) return true;
                    else tkerr("missing ; in struct declaration");
                } else tkerr("missing } in struct declaration");
            }
            else if (varDef()) {
                tkerr("missing { in struct declaration");
            }
        }
    }
    iTk = start;
    return false;
}

bool fnParam() {
    Token *start = iTk;
    Type t;
    if (typeBase(&t)) {
        if (consume(ID)) {
            Token *tkName = consumedTk;
            if (arrayDecl(&t)) t.n = 0;

            if(findSymbolInDomain(symTable, tkName->text))tkerr("symbol reassigned: %s", tkName->text);
            Symbol *s = addSymbolToDomain(symTable, newSymbol(tkName->text, SK_PARAM));
            s->type = t;
            s->owner = owner;
            s->paramIdx = symbolsLen(owner->fn.params);

            addSymbolToList(&owner->fn.params, dupSymbol(s));
            return true;
        } //else tkerr("missing identifier");
    }
    iTk = start;
    return false;
}

bool fnDef() {
    Token *start = iTk;
    Type t;
    if (typeBase(&t) || consume(VOID)) {
        if (consumedTk->code == VOID) {
            t.tb = TB_VOID;
            t.n = -1;
        }
        if (consume(ID)) {
            Token *tkName = consumedTk;
            if (consume(LPAR)) {
                if(findSymbolInDomain(symTable, tkName->text))tkerr("symbol reassigned: %s", tkName->text);
                Symbol *fn = addSymbolToDomain(symTable, newSymbol(tkName->text, SK_FN));
                fn->type = t;
                owner = fn;
                pushDomain();

                if (consume(VOID)) {
                } else if (fnParam()) {
                    while (consume(COMMA)) {
                        if (!fnParam()) tkerr("parameter missing or invalid in function declaration");
                    }
                }
                if (consume(RPAR)) {
                    if (stmCompound(false)) {
                        dropDomain();
                        owner = NULL;
                        return true;
                    }
                    tkerr("missing function body");
                } else tkerr("missing ) in function declaration");
            }
        }
        else if (consume(LPAR)) {
            tkerr("missing function name");
        }
    }
    iTk = start;
    return false;
}

bool stmCompound(bool newDomain) {
    Token *start = iTk;
    if (consume(LACC)) {
        if(newDomain) pushDomain();
        while (varDef() || stm()) {}
        if (consume(RACC)) {
            if(newDomain) dropDomain();
            return true;
        }
        else tkerr("missing }");
    }
    iTk = start;
    return false;
}

bool stm() {
    Token *start = iTk;
    if (stmCompound(true)) return true;

    if (consume(IF)) {
        if (consume(LPAR)) {
            if (expr()) {
                if (consume(RPAR)) {
                    if (stm()) {
                        if (consume(ELSE)) {
                            if (!stm()) tkerr("missing else body");
                        }
                        return true;
                    } else tkerr("missing if body");
                } else tkerr("missing )");
            } else tkerr("invalid if condition");
        } else tkerr("missing (");
    }
    iTk = start;

    if (consume(WHILE)) {
        if (consume(LPAR)) {
            if (expr()) {
                if (consume(RPAR)) {
                    if (stm()) return true;
                    else tkerr("missing while body");
                } else tkerr("missing )");
            } else tkerr("invalid while condition");
        } else tkerr("missing (");
    }
    iTk = start;

    if (consume(RETURN)) {
        expr();
        if (consume(SEMICOLON)) return true;
        else tkerr("missing ;");
    }
    iTk = start;

    if (expr()) {
        if (consume(SEMICOLON)) return true;
        else tkerr("missing ;");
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
            else tkerr("missing expression after =");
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
        } else tkerr("missing expression after ||");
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
        } else tkerr("missing expression after &&");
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
    if (consume(EQUAL)) {
        if (exprRel()) {
            if (exprEqPrim()) return true;
        } else tkerr("missing expression after ==");
    }
    else if (consume(NOTEQ)) {
        if (exprRel()) {
            if (exprEqPrim()) return true;
        } else tkerr("missing expression after !=");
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
    if (consume(LESS)) {
        if (exprAdd()) {
            if (exprRelPrim()) return true;
        } else tkerr("missing expression after <");
    }
    else if (consume(LESSEQ)) {
        if (exprAdd()) {
            if (exprRelPrim()) return true;
        } else tkerr("missing expression after <=");
    }
    else if (consume(GREATER)) {
        if (exprAdd()) {
            if (exprRelPrim()) return true;
        } else tkerr("missing expression after >");
    }
    else if (consume(GREATEREQ)) {
        if (exprAdd()) {
            if (exprRelPrim()) return true;
        } else tkerr("missing expression after >=");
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
    if (consume(ADD)) {
        if (exprMul()) {
            if (exprAddPrim()) return true;
        } else tkerr("missing expression after +");
    }
    else if (consume(SUB)) {
        if (exprMul()) {
            if (exprAddPrim()) return true;
        } else tkerr("missing expression after -");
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
        } else tkerr("missing expression after *");
    }
    else if (consume(DIV)) {
        if (exprCast()) {
            if (exprMulPrim()) return true;
        } else tkerr("missing expression after /");
    }
    return true;
}

bool exprCast() {
    Token *start = iTk;
    if (consume(LPAR)) {
        Type t;
        if (typeBase(&t)) {
            arrayDecl(&t);
            if (consume(RPAR)) {
                if (exprCast()) return true;
                else tkerr("missing expression after cast");
            } else tkerr("missing )");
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
        else tkerr("missing expression after unary operator");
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
            } else tkerr("missing ]");
        } else tkerr("[] cannot be empty");
    }
    if (consume(DOT)) {
        if (consume(ID)) {
            if (exprPostfixPrim()) return true;
        } else tkerr("missing field after .");
    }
    return true;
}

bool exprPrimary() {
    Token *start = iTk;
    if (consume(ID)) {
        if (consume(LPAR)) {
            if (expr()) {
                while (consume(COMMA)) {
                    if (!expr()) tkerr("missing expression after ,");
                }
            }
            if (consume(RPAR)) return true;
            else tkerr("missing )");
        }
        return true;
    }
    if (consume(INT) || consume(DOUBLE) || consume(CHAR) || consume(STRING)) return true;

    if (consume(LPAR)) {
        if (expr()) {
            if (consume(RPAR)) return true;
            else tkerr("missing )");
        } else tkerr("invalid expression after )");
    }

    iTk = start;
    return false;
}

bool unit() {
    pushDomain();
    while (true) {
        if (structDef()) {}
        else if (fnDef()) {}
        else if (varDef()) {}
        else break;
    }
    if (consume(END)) {
        showDomain(symTable, "Global");
        dropDomain();
        return true;
    }
    return false;
}

void parse(Token *tokens) {
    iTk = tokens;
    if (!unit()) tkerr("syntax error");
    printf("syntax ok");
}