#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdbool.h>

#include "../include/utils.h"
#include "../include/parser.h"
#include "../include/ad.h"
#include "../include/at.h"
#include "../include/vm.h"
#include "../include/gc.h"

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
bool expr(Ret *r);
bool exprAssign(Ret *r);
bool exprOr(Ret *r);
bool exprOrPrim(Ret *r);
bool exprAnd(Ret *r);
bool exprAndPrim(Ret *r);
bool exprEq(Ret *r);
bool exprEqPrim(Ret *r);
bool exprRel(Ret *r);
bool exprRelPrim(Ret *r);
bool exprAdd(Ret *r);
bool exprAddPrim(Ret *r);
bool exprMul(Ret *r);
bool exprMulPrim(Ret *r);
bool exprCast(Ret *r);
bool exprUnary(Ret *r);
bool exprPostfix(Ret *r);
bool exprPostfixPrim(Ret *r);
bool exprPrimary(Ret *r);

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
                if (t.n == 0) tkerr("a vector variable must have a specified dimension");
            }

            if (consume(ASSIGN)) {
                Ret rExpr;
                if (!expr(&rExpr)) tkerr("missing expression");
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
        } else tkerr("missing identifier");
    }
    iTk = start;
    return false;
}

bool fnDef() {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    Type t;
    if (typeBase(&t) || consume(VOID)) {
        if (consumedTk->code == VOID) {
            t.tb = TB_VOID;
            t.n = -1;
        }
        if (consume(ID)) {
            Token *tkName = consumedTk;
            if (consume(LPAR)) {
                if(findSymbolInDomain(symTable, tkName->text)) tkerr("symbol reassigned: %s", tkName->text);
                Symbol *fn = addSymbolToDomain(symTable, newSymbol(tkName->text, SK_FN));
                fn->type = t;
                owner = fn;
                pushDomain();

                addInstr(&fn->fn.instr, OP_ENTER); // GC

                if (consume(VOID)) {
                } else if (fnParam()) {
                    while (consume(COMMA)) {
                        if (!fnParam()) tkerr("parameter missing or invalid in function declaration");
                    }
                }
                if (consume(RPAR)) {
                    if (stmCompound(false)) {
                        fn->fn.instr->arg.i = symbolsLen(fn->fn.locals); // GC
                        if (fn->type.tb == TB_VOID) {
                            addInstrWithInt(&fn->fn.instr, OP_RET_VOID, symbolsLen(fn->fn.params)); // GC
                        }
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
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool stmCompound(bool newDomain) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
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
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool stm() {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    Ret rCond, rExpr;

    if (stmCompound(true)) return true;

    if (consume(IF)) {
        if (consume(LPAR)) {
            if (expr(&rCond)) {
                if (!canBeScalar(&rCond)) tkerr("the if condition must be a scalar value");

                addRVal(&owner->fn.instr, rCond.lval, &rCond.type); // GC
                Type intType = {TB_INT, NULL, -1}; // GC
                insertConvIfNeeded(lastInstr(owner->fn.instr), &rCond.type, &intType); // GC
                Instr *ifJF = addInstr(&owner->fn.instr, OP_JF); // GC

                if (consume(RPAR)) {
                    if (stm()) {
                        if (consume(ELSE)) {
                            Instr *ifJMP = addInstr(&owner->fn.instr, OP_JMP); // GC
                            ifJF->arg.instr = addInstr(&owner->fn.instr, OP_NOP); // GC

                            if (!stm()) tkerr("missing else body");

                            ifJMP->arg.instr = addInstr(&owner->fn.instr, OP_NOP); // GC
                        } else {
                            ifJF->arg.instr = addInstr(&owner->fn.instr, OP_NOP); // GC
                        }
                        return true;
                    } else tkerr("missing if body");
                } else tkerr("missing )");
            } else tkerr("invalid if condition");
        } else tkerr("missing (");
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);

    if (consume(WHILE)) {
        Instr *beforeWhileCond = lastInstr(owner->fn.instr); // GC
        if (consume(LPAR)) {
            if (expr(&rCond)) {
                if (!canBeScalar(&rCond)) tkerr("the while condition must be a scalar value");

                addRVal(&owner->fn.instr, rCond.lval, &rCond.type); // GC
                Type intType = {TB_INT, NULL, -1}; // GC
                insertConvIfNeeded(lastInstr(owner->fn.instr), &rCond.type, &intType); // GC
                Instr *whileJF = addInstr(&owner->fn.instr, OP_JF); // GC

                if (consume(RPAR)) {
                    if (stm()) {
                        addInstr(&owner->fn.instr, OP_JMP)->arg.instr = beforeWhileCond ? beforeWhileCond->next : owner->fn.instr; // GC
                        whileJF->arg.instr = addInstr(&owner->fn.instr, OP_NOP); // GC
                        return true;
                    } else tkerr("missing while body");
                } else tkerr("missing )");
            } else tkerr("invalid while condition");
        } else tkerr("missing (");
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);

    if (consume(RETURN)) {
        if (expr(&rExpr)) {
            if (owner->type.tb == TB_VOID) tkerr("a void function cannot return a value");
            if (!canBeScalar(&rExpr)) tkerr("the return value must be a scalar value");
            if (!convTo(&rExpr.type, &owner->type)) tkerr("cannot convert the return expression type to the function return type");

            addRVal(&owner->fn.instr, rExpr.lval, &rExpr.type); // GC
            insertConvIfNeeded(lastInstr(owner->fn.instr), &rExpr.type, &owner->type); // GC
            addInstrWithInt(&owner->fn.instr, OP_RET, symbolsLen(owner->fn.params)); // GC

            if (consume(SEMICOLON)) return true;
            else tkerr("missing ;");
        } else {
            if (owner->type.tb != TB_VOID) tkerr("a non-void function must return a value");

            addInstrWithInt(&owner->fn.instr, OP_RET_VOID, symbolsLen(owner->fn.params)); // GC

            if (consume(SEMICOLON)) return true;
            else tkerr("missing ;");
        }
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);

    if (expr(&rExpr)) {
        if (rExpr.type.tb != TB_VOID) addInstr(&owner->fn.instr, OP_DROP); // GC
        if (consume(SEMICOLON)) return true;
        else tkerr("missing ;");
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);

    if (consume(SEMICOLON)) return true;

    return false;
}

bool expr(Ret *r) {
    return exprAssign(r);
}

bool exprAssign(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    Ret rDst;
    if (exprUnary(&rDst)) {
        if (consume(ASSIGN)) {
            if (exprAssign(r)) {
                if (!rDst.lval) tkerr("the assign destination must be a left-value");
                if (rDst.ct) tkerr("the assign destination cannot be constant");
                if (!canBeScalar(&rDst)) tkerr("the assign destination must be scalar");
                if (!convTo(&r->type, &rDst.type)) tkerr("the assign source cannot be converted to destination");
                if (!canBeScalar(r)) tkerr("the assign source must be scalar");
                r->lval = false;
                r->ct = true;

                addRVal(&owner->fn.instr, r->lval, &r->type); // GC
                insertConvIfNeeded(lastInstr(owner->fn.instr), &r->type, &rDst.type); // GC
                switch(rDst.type.tb){
                    case TB_INT: addInstr(&owner->fn.instr, OP_STORE_I); break;
                    case TB_DOUBLE: addInstr(&owner->fn.instr, OP_STORE_F); break;
                }

                return true;
            } else tkerr("missing expression after =");
        }
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);

    if (exprOr(r)) return true;

    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprOr(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (exprAnd(r)) {
        if (exprOrPrim(r)) return true;
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprOrPrim(Ret *r) {
    if (consume(OR)) {
        Ret right;
        if (exprAnd(&right)) {
            Type tDst;
            if (!arithTypeTo(&r->type, &right.type, &tDst)) tkerr("invalid operand type for ||");
            *r = (Ret){{TB_INT, NULL, -1}, false, true};
            if (exprOrPrim(r)) return true;
        } else tkerr("missing expression after ||");
    }
    return true;
}

bool exprAnd(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (exprEq(r)) {
        if (exprAndPrim(r)) return true;
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprAndPrim(Ret *r) {
    if (consume(AND)) {
        Ret right;
        if (exprEq(&right)) {
            Type tDst;
            if (!arithTypeTo(&r->type, &right.type, &tDst)) tkerr("invalid operand type for &&");
            *r = (Ret){{TB_INT, NULL, -1}, false, true};
            if (exprAndPrim(r)) return true;
        } else tkerr("missing expression after &&");
    }
    return true;
}

bool exprEq(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (exprRel(r)) {
        if (exprEqPrim(r)) return true;
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprEqPrim(Ret *r) {
    if (consume(EQUAL) || consume(NOTEQ)) {
        Token *op = consumedTk;
        Ret right;
        if (exprRel(&right)) {
            Type tDst;
            if (!arithTypeTo(&r->type, &right.type, &tDst)) {
                if (op->code == EQUAL) tkerr("invalid operand type for ==");
                else tkerr("invalid operand type for !=");
            }
            *r = (Ret){{TB_INT, NULL, -1}, false, true};
            if (exprEqPrim(r)) return true;
        } else {
            if (op->code == EQUAL) tkerr("missing expression after ==");
            else tkerr("missing expression after !=");
        }
    }
    return true;
}

bool exprRel(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (exprAdd(r)) {
        if (exprRelPrim(r)) return true;
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprRelPrim(Ret *r) {
    if (consume(LESS) || consume(LESSEQ) || consume(GREATER) || consume(GREATEREQ)) {
        Token *op = consumedTk;
        Instr *lastLeft = owner ? lastInstr(owner->fn.instr) : NULL; // GC
        addRVal(&owner->fn.instr, r->lval, &r->type); // GC

        Ret right;
        if (exprAdd(&right)) {
            Type tDst;
            if (!arithTypeTo(&r->type, &right.type, &tDst)) {
                if (op->code == LESS) tkerr("invalid operand type for <");
                else if (op->code == LESSEQ) tkerr("invalid operand type for <=");
                else if (op->code == GREATER) tkerr("invalid operand type for >");
                else if (op->code == GREATEREQ) tkerr("invalid operand type for >=");
            }

            addRVal(&owner->fn.instr, right.lval, &right.type); // GC
            insertConvIfNeeded(lastLeft, &r->type, &tDst); // GC
            insertConvIfNeeded(lastInstr(owner->fn.instr), &right.type, &tDst); // GC

            switch(op->code) {
                case LESS:
                    switch(tDst.tb){
                        case TB_INT: addInstr(&owner->fn.instr, OP_LESS_I); break;
                        case TB_DOUBLE: addInstr(&owner->fn.instr, OP_LESS_F); break;
                    }
                    break;
            }

            *r = (Ret){{TB_INT, NULL, -1}, false, true};
            if (exprRelPrim(r)) return true;
        } else {
            if (op->code == LESS) tkerr("missing expression after <");
            else if (op->code == LESSEQ) tkerr("missing expression after <=");
            else if (op->code == GREATER) tkerr("missing expression after >");
            else if (op->code == GREATEREQ) tkerr("missing expression after >=");
        }
    }
    return true;
}

bool exprAdd(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (exprMul(r)) {
        if (exprAddPrim(r)) return true;
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprAddPrim(Ret *r) {
    if (consume(ADD) || consume(SUB)) {
        Token *op = consumedTk;
        Instr *lastLeft = owner ? lastInstr(owner->fn.instr) : NULL; // GC
        addRVal(&owner->fn.instr, r->lval, &r->type); // GC

        Ret right;
        if (exprMul(&right)) {
            Type tDst;
            if (!arithTypeTo(&r->type, &right.type, &tDst)) {
                if (op->code == ADD) tkerr("invalid operand type for +");
                else tkerr("invalid operand type for -");
            }

            addRVal(&owner->fn.instr, right.lval, &right.type); // GC
            insertConvIfNeeded(lastLeft, &r->type, &tDst); // GC
            insertConvIfNeeded(lastInstr(owner->fn.instr), &right.type, &tDst); // GC

            switch(op->code) {
                case ADD:
                    switch(tDst.tb){
                        case TB_INT: addInstr(&owner->fn.instr, OP_ADD_I); break;
                        case TB_DOUBLE: addInstr(&owner->fn.instr, OP_ADD_F); break;
                    }
                    break;
                case SUB:
                    switch(tDst.tb){
                        case TB_INT: addInstr(&owner->fn.instr, OP_SUB_I); break;
                        case TB_DOUBLE: addInstr(&owner->fn.instr, OP_SUB_F); break;
                    }
                    break;
            }

            *r = (Ret){tDst, false, true};
            if (exprAddPrim(r)) return true;
        } else {
            if (op->code == ADD) tkerr("missing expression after +");
            else tkerr("missing expression after -");
        }
    }
    return true;
}

bool exprMul(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (exprCast(r)) {
        if (exprMulPrim(r)) return true;
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprMulPrim(Ret *r) {
    if (consume(MUL) || consume(DIV)) {
        Token *op = consumedTk;
        Instr *lastLeft = owner ? lastInstr(owner->fn.instr) : NULL; // GC
        addRVal(&owner->fn.instr, r->lval, &r->type); // GC

        Ret right;
        if (exprCast(&right)) {
            Type tDst;
            if (!arithTypeTo(&r->type, &right.type, &tDst)) {
                if (op->code == MUL) tkerr("invalid operand type for *");
                else tkerr("invalid operand type for /");
            }

            addRVal(&owner->fn.instr, right.lval, &right.type); // GC
            insertConvIfNeeded(lastLeft, &r->type, &tDst); // GC
            insertConvIfNeeded(lastInstr(owner->fn.instr), &right.type, &tDst); // GC

            switch(op->code) {
                case MUL:
                    switch(tDst.tb){
                        case TB_INT: addInstr(&owner->fn.instr, OP_MUL_I); break;
                        case TB_DOUBLE: addInstr(&owner->fn.instr, OP_MUL_F); break;
                    }
                    break;
                case DIV:
                    switch(tDst.tb){
                        case TB_INT: addInstr(&owner->fn.instr, OP_DIV_I); break;
                        case TB_DOUBLE: addInstr(&owner->fn.instr, OP_DIV_F); break;
                    }
                    break;
            }

            *r = (Ret){tDst, false, true};
            if (exprMulPrim(r)) return true;
        } else {
            if (op->code == MUL) tkerr("missing expression after *");
            else tkerr("missing expression after /");
        }
    }
    return true;
}

bool exprCast(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (consume(LPAR)) {
        Type t;
        Ret op;
        if (typeBase(&t)) {
            arrayDecl(&t);
            if (consume(RPAR)) {
                if (exprCast(&op)) {
                    if (t.tb == TB_STRUCT) tkerr("cannot convert to a struct type");
                    if (op.type.tb == TB_STRUCT) tkerr("cannot convert a struct");
                    if (op.type.n >= 0 && t.n < 0) tkerr("an array can be converted only to another array");
                    if (op.type.n < 0 && t.n >= 0) tkerr("a scalar can be converted only to another scalar");

                    *r = (Ret){t, false, true};
                    return true;
                } else tkerr("missing expression after cast");
            } else tkerr("missing )");
        }
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);
    if (exprUnary(r)) return true;

    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprUnary(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (consume(SUB) || consume(NOT)) {
        if (exprUnary(r)) {
            if (!canBeScalar(r)) tkerr("unary - or ! must have a scalar operand");
            r->lval = false;
            r->ct = true;
            return true;
        } else tkerr("missing expression after unary operator");
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);
    if (exprPostfix(r)) return true;

    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprPostfix(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (exprPrimary(r)) {
        if (exprPostfixPrim(r)) return true;
    }
    iTk = start;
    if (owner) delInstrAfter(startInstr);
    return false;
}

bool exprPostfixPrim(Ret *r) {
    if (consume(LBRACKET)) {
        Ret idx;
        if (expr(&idx)) {
            if (consume(RBRACKET)) {
                if (r->type.n < 0) tkerr("only an array can be indexed");
                Type tInt = {TB_INT, NULL, -1};
                if (!convTo(&idx.type, &tInt)) tkerr("the index is not convertible to int");
                r->type.n = -1;
                r->lval = true;
                r->ct = false;
                if (exprPostfixPrim(r)) return true;
            } else tkerr("missing ]");
        } else tkerr("[] cannot be empty");
    }
    if (consume(DOT)) {
        if (consume(ID)) {
            Token *tkName = consumedTk;
            if (r->type.tb != TB_STRUCT) tkerr("a field can only be selected from a struct");
            Symbol *s = findSymbolInList(r->type.s->structMembers, tkName->text);
            if (!s) tkerr("the structure %s does not have a field %s", r->type.s->name, tkName->text);
            *r = (Ret){s->type, true, s->type.n >= 0};
            if (exprPostfixPrim(r)) return true;
        } else tkerr("missing field after .");
    }
    return true;
}

bool exprPrimary(Ret *r) {
    Token *start = iTk;
    Instr *startInstr = owner ? lastInstr(owner->fn.instr) : NULL;
    if (consume(ID)) {
        Token *tkName = consumedTk;
        Symbol *s = findSymbol(tkName->text);
        if (!s) tkerr("undefined id: %s", tkName->text);

        if (consume(LPAR)) {
            if (s->kind != SK_FN) tkerr("only a function can be called");
            Ret rArg;
            Symbol *param = s->fn.params;

            if (expr(&rArg)) {
                if (!param) tkerr("too many arguments in function call");
                if (!convTo(&rArg.type, &param->type)) tkerr("in call, cannot convert the argument type to the parameter type");

                addRVal(&owner->fn.instr, rArg.lval, &rArg.type); // GC
                insertConvIfNeeded(lastInstr(owner->fn.instr), &rArg.type, &param->type); // GC

                param = param->next;
                while (consume(COMMA)) {
                    if (!expr(&rArg)) tkerr("missing expression after ,");
                    if (!param) tkerr("too many arguments in function call");
                    if (!convTo(&rArg.type, &param->type)) tkerr("in call, cannot convert the argument type to the parameter type");

                    addRVal(&owner->fn.instr, rArg.lval, &rArg.type); // GC
                    insertConvIfNeeded(lastInstr(owner->fn.instr), &rArg.type, &param->type); // GC

                    param = param->next;
                }
            }
            if (consume(RPAR)) {
                if (param) tkerr("too few arguments in function call");
                *r = (Ret){s->type, false, true};

                if (s->fn.extFnPtr) {
                    addInstr(&owner->fn.instr, OP_CALL_EXT)->arg.extFnPtr = s->fn.extFnPtr; // GC
                } else {
                    addInstr(&owner->fn.instr, OP_CALL)->arg.instr = s->fn.instr; // GC
                }

                return true;
            }
            else tkerr("missing )");
        }

        if (s->kind == SK_FN) tkerr("a function can only be called");
        *r = (Ret){s->type, true, s->type.n >= 0};

        if (s->kind == SK_VAR) {
            if (s->owner == NULL) {
                addInstr(&owner->fn.instr, OP_ADDR)->arg.p = s->varMem; // GC
            } else {
                switch (s->type.tb) {
                    case TB_INT: addInstrWithInt(&owner->fn.instr, OP_FPADDR_I, s->varIdx + 1); break; // GC
                    case TB_DOUBLE: addInstrWithInt(&owner->fn.instr, OP_FPADDR_F, s->varIdx + 1); break; // GC
                }
            }
        }
        if (s->kind == SK_PARAM) {
            switch (s->type.tb) {
                case TB_INT:
                    addInstrWithInt(&owner->fn.instr, OP_FPADDR_I, s->paramIdx - symbolsLen(s->owner->fn.params) - 1); break; // GC
                case TB_DOUBLE:
                    addInstrWithInt(&owner->fn.instr, OP_FPADDR_F, s->paramIdx - symbolsLen(s->owner->fn.params) - 1); break; // GC
            }
        }

        return true;
    }

    if (consume(INT)) {
        *r = (Ret){{TB_INT, NULL, -1}, false, true};
        addInstrWithInt(&owner->fn.instr, OP_PUSH_I, consumedTk->i); // GC
        return true;
    }
    if (consume(DOUBLE)) {
        *r = (Ret){{TB_DOUBLE, NULL, -1}, false, true};
        addInstrWithDouble(&owner->fn.instr, OP_PUSH_F, consumedTk->d); // GC
        return true;
    }
    if (consume(CHAR)) {
        *r = (Ret){{TB_CHAR, NULL, -1}, false, true};
        return true;
    }
    if (consume(STRING)) {
        *r = (Ret){{TB_CHAR, NULL, 0}, false, true};
        return true;
    }

    if (consume(LPAR)) {
        if (expr(r)) {
            if (consume(RPAR)) return true;
            else tkerr("missing )");
        }
    }

    iTk = start;
    if (owner) delInstrAfter(startInstr);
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
        return true;
    }
    return false;
}

void parse(Token *tokens) {
    iTk = tokens;
    if (!unit()) tkerr("syntax error");
    printf("syntax ok\n");
    Symbol *symMain = findSymbolInDomain(symTable, "main");
    if (!symMain) tkerr("missing main function");

    Instr *entryCode = NULL;
    addInstr(&entryCode, OP_CALL)->arg.instr = symMain->fn.instr;
    addInstr(&entryCode, OP_HALT);
    run(entryCode);
}