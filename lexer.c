#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

#include "lexer.h"
#include "utils.h"

Token *tokens;	// single linked list of tokens
Token *lastTk;		// the last token in list

int line=1;		// the current line in the input file

// adds a token to the end of the tokens list and returns it
// sets its code and line
Token *addTk(int code){
	Token *tk=safeAlloc(sizeof(Token));
	tk->code=code;
	tk->line=line;
	tk->next=NULL;
	if(lastTk){
		lastTk->next=tk;
		}else{
		tokens=tk;
		}
	lastTk=tk;
	return tk;
	}

char *extract(const char *begin, const char *end) {
   size_t length = end - begin;
   char *str = (char *)malloc(length + 1);

   if (!str) err("Memory allocation failed in extract");

   memcpy(str, begin, length);
   str[length] = '\0';

   return str;
}

char get_escape_char(char c) {
   switch(c) {
      case 'a': return '\a';
      case 'b': return '\b';
      case 'f': return '\f';
      case 'n': return '\n';
      case 'r': return '\r';
      case 't': return '\t';
      case 'v': return '\v';
      case '\\': return '\\';
      case '\'': return '\'';
      case '"': return '"';
      case '0': return '\0';
      default: err("Invalid escape character: \\%c", c);
   }
}

Token *tokenize(const char *pch) {
   const char *start;
   Token *tk;
   for(;;) {
      switch(*pch){
         // spatii si linii noi
         case ' ':case '\t':pch++;break;
         case '\r':
            if(pch[1]=='\n')pch++;
         case '\n':
            line++;
            pch++;
            break;
         case '\0':addTk(END); return tokens;

            // delimitatori
         case ',': addTk(COMMA); pch++; break;
         case ';': addTk(SEMICOLON); pch++; break;
         case '(': addTk(LPAR); pch++; break;
         case ')': addTk(RPAR); pch++; break;
         case '[': addTk(LBRACKET); pch++; break;
         case ']': addTk(RBRACKET); pch++; break;
         case '{': addTk(LACC); pch++; break;
         case '}': addTk(RACC); pch++; break;

            // operatori matematici
         case '+': addTk(ADD); pch++; break;
         case '-': addTk(SUB); pch++; break;
         case '*': addTk(MUL); pch++; break;

            // impartire si comentarii
         case '/':
            if(pch[1]=='/'){
               while(*pch!='\n' && *pch!='\r' && *pch!='\0') pch++;
            } else {
               addTk(DIV);
               pch++;
            }
            break;

            // operatori logici
         case '=':
            if(pch[1]=='='){ addTk(EQUAL); pch+=2; }
            else { addTk(ASSIGN); pch++; }
            break;
         case '!':
            if(pch[1]=='='){ addTk(NOTEQ); pch+=2; }
            else { addTk(NOT); pch++; }
            break;
         case '<':
            if(pch[1]=='='){ addTk(LESSEQ); pch+=2; }
            else { addTk(LESS); pch++; }
            break;
         case '>':
            if(pch[1]=='='){ addTk(GREATEREQ); pch+=2; }
            else { addTk(GREATER); pch++; }
            break;
         case '&':
            if(pch[1]=='&'){ addTk(AND); pch+=2; }
            else err("invalid char: %c", *pch);
            break;
         case '|':
            if(pch[1]=='|'){ addTk(OR); pch+=2; }
            else err("invalid char: %c", *pch);
            break;

            // constante caracter
         case '\'': {
            pch++; // sari peste '\'
            char char_val;
            if (*pch == '\\') {
               pch++;
               char_val = get_escape_char(*pch);
            } else {
               char_val = *pch;
            }
            pch++; // treci la următorul caracter
            if (*pch != '\'') err("Missing closing ' for char constant");
            pch++; // sari peste ' de închidere

            tk = addTk(CHAR);
            // alocăm 2 bytes: caracterul efectiv + terminatorul nul \0
            tk->text = (char*)malloc(2);
            tk->text[0] = char_val;
            tk->text[1] = '\0';
            break;
         }

            // constante șir de caractere [cite: 22]
         case '"': {
            pch++; // sari peste " de deschidere
            const char *strStart = pch;
            int max_len = 0;

            // Prima trecere: validăm [cite: 24] și numărăm lungimea maximă necesară
            while(*pch != '"' && *pch != '\0') {
               if(*pch == '\\') pch += 2;
               else pch++;
               max_len++;
            }
            if(*pch != '"') err("Unterminated string constant");

            // A doua trecere: construim string-ul "curat"
            char *text = (char*)malloc(max_len + 1);
            char *pText = text;
            pch = strStart;

            while(*pch != '"') {
               if(*pch == '\\') {
                  pch++;
                  *pText++ = get_escape_char(*pch);
               } else {
                  *pText++ = *pch;
               }
               pch++;
            }
            *pText = '\0'; // terminăm noul string curat
            pch++; // sari peste " de închidere

            tk = addTk(STRING);
            tk->text = text;
            break;

            // punct (DOT) sau inceput de double
            case '.':
            if(isdigit(pch[1])){
               start = pch++;
               while(isdigit(*pch)) pch++;
               if(*pch=='e' || *pch=='E'){
                  pch++;
                  if(*pch=='+' || *pch=='-') pch++;
                  while(isdigit(*pch)) pch++;
               }
               tk = addTk(DOUBLE);
               tk->text = extract(start, pch);
            } else {
               addTk(DOT);
               pch++;
            }
            break;

            default:
            // cuvinte cheie
            if(isalpha(*pch)||*pch=='_'){
               for(start=pch++;isalnum(*pch)||*pch=='_';pch++){}
               char *text=extract(start,pch);

               if(strcmp(text,"char")==0) addTk(TYPE_CHAR);
               else if(strcmp(text,"double")==0) addTk(TYPE_DOUBLE);
               else if(strcmp(text,"else")==0) addTk(ELSE);
               else if(strcmp(text,"if")==0) addTk(IF);
               else if(strcmp(text,"int")==0) addTk(TYPE_INT);
               else if(strcmp(text,"return")==0) addTk(RETURN);
               else if(strcmp(text,"struct")==0) addTk(STRUCT);
               else if(strcmp(text,"void")==0) addTk(VOID);
               else if(strcmp(text,"while")==0) addTk(WHILE);
               else{
                  tk=addTk(ID);
                  tk->text=text;
               }
            }
            // constante numerice (int / double)
            else if(isdigit(*pch)){
               start = pch++;
               while(isdigit(*pch)) pch++;
               if(*pch=='.' || *pch=='e' || *pch=='E'){
                  if(*pch=='.') {
                     pch++;
                     while(isdigit(*pch)) pch++;
                  }
                  if(*pch=='e' || *pch=='E'){
                     pch++;
                     if(*pch=='+' || *pch=='-') pch++;
                     while(isdigit(*pch)) pch++;
                  }
                  tk = addTk(DOUBLE);
                  tk->text = extract(start, pch);
               } else {
                  tk = addTk(INT);
                  tk->text = extract(start, pch);
               }
            }
            else err("invalid char: %c (%d)",*pch,*pch);
         }
      }
   }
}

void showTokens(const Token *tokens){
	for(const Token *tk=tokens;tk;tk=tk->next){
		printf("%d\n",tk->code);
		}
	}

const char *tkNames[] = {
   "ID",
   "TYPE_CHAR", "TYPE_DOUBLE", "ELSE", "IF", "TYPE_INT", "RETURN", "STRUCT", "VOID", "WHILE",
   "INT", "DOUBLE", "CHAR", "STRING",
   "COMMA", "SEMICOLON", "LPAR", "RPAR", "LBRACKET", "RBRACKET", "LACC", "RACC", "END",
   "ADD", "SUB", "MUL", "DIV", "DOT", "AND", "OR", "NOT", "ASSIGN", "EQUAL", "NOTEQ", "LESS", "LESSEQ", "GREATER", "GREATEREQ"
};

void showTokenNames(const Token *tokens){
   for(const Token *tk=tokens; tk; tk=tk->next){
      printf("%d %s", tk->line, tkNames[tk->code]);

      if(tk->code == ID || tk->code == INT || tk->code == DOUBLE || tk->code == STRING || tk->code == CHAR) {
         printf(":%s", tk->text);
      }
      printf("\n");
   }
}
