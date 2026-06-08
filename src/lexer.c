#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

#include "../include/lexer.h"
#include "../include/utils.h"

Token *tokens;
Token *lastTk;

int line=1;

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
         // spaces and newlines
         case ' ':case '\t':pch++;break;
         case '\r':
            if(pch[1]=='\n')pch++;
         case '\n':
            line++;
            pch++;
            break;
         case '\0':addTk(END); return tokens;

            // delimiters
         case ',': addTk(COMMA); pch++; break;
         case ';': addTk(SEMICOLON); pch++; break;
         case '(': addTk(LPAR); pch++; break;
         case ')': addTk(RPAR); pch++; break;
         case '[': addTk(LBRACKET); pch++; break;
         case ']': addTk(RBRACKET); pch++; break;
         case '{': addTk(LACC); pch++; break;
         case '}': addTk(RACC); pch++; break;

            // arithmetic operators
         case '+': addTk(ADD); pch++; break;
         case '-': addTk(SUB); pch++; break;
         case '*': addTk(MUL); pch++; break;

            // division and comments
         case '/':
            if(pch[1]=='/'){
               while(*pch!='\n' && *pch!='\r' && *pch!='\0') pch++;
            } else if(pch[1]=='*'){
               pch+=2;
               while(!(*pch=='*' && pch[1]=='/')) {
                  if(*pch=='\0') err("Unterminated block comment");
                  if(*pch=='\n') line++;
                  pch++;
               }
               pch+=2;
            } else {
               addTk(DIV);
               pch++;
            }
            break;

            // logical operators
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
         case '\'': {
            pch++; // sari peste '
            char char_val;
            if (*pch == '\\') {
               pch++;
               char_val = get_escape_char(*pch);
            } else {
               char_val = *pch;
            }
            pch++;
            if (*pch != '\'') err("Missing closing ' for char constant");
            pch++;

            tk = addTk(CHAR);
            tk->text = (char*)malloc(2);
            tk->text[0] = char_val;
            tk->text[1] = '\0';
            break;
         }

            // strings
         case '"': {
               pch++;
               const char *strStart = pch;
               int max_len = 0;

               // Prima trecere
               while(*pch != '"' && *pch != '\0') {
                  if(*pch == '\\') pch += 2;
                  else pch++;
                  max_len++;
               }
               if(*pch != '"') err("Unterminated string constant");

               // A doua trecere
               char *text = (char*)malloc(max_len + 1);
               char *pText = text;
               pch = strStart;

               while(*pch != '"') {
                  if(*pch == '\\') {
                     pch++;
                     if (*pch != 'r')
                        *pText++ = get_escape_char(*pch);
                  } else {
                     *pText++ = *pch;
                  }
                  pch++;
               }
               *pText = '\0';
               pch++;

               tk = addTk(STRING);
               tk->text = text;
               break;
            }
            // dot or double
         case '.':
            if(isdigit(pch[1])){
               start = pch++;
               while(isdigit(*pch)) pch++;
               if(*pch=='e' || *pch=='E'){
                  pch++;
                  if(*pch=='+' || *pch=='-') pch++;
                  while(isdigit(*pch)) pch++;
               }
               char *text = extract(start, pch);
               tk = addTk(DOUBLE);
               tk->d = atof(text);
               free(text);
            } else {
               addTk(DOT);
               pch++;
            }
            break;

            default:
            if(isalpha(*pch)||*pch=='_'){
               for(start=pch++;isalnum(*pch)||*pch=='_';pch++){}
               char *text=extract(start,pch);
               // check for keywords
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
            // int or double
            else if(isdigit(*pch)){
               start = pch++;
               while(isdigit(*pch)) pch++;
               if(*pch=='.' || *pch=='e' || *pch=='E'){
                  if(*pch=='.') {
                     pch++;
                     if (!isdigit(*pch)) err("Unterminated float constant");
                     while(isdigit(*pch)) pch++;
                  }
                  if(*pch=='e' || *pch=='E'){
                     pch++;
                     if(*pch=='+' || *pch=='-') pch++;
                     if (!isdigit(*pch)) err("Unterminated float constant after exponent");
                     while(isdigit(*pch)) pch++;
                  }
                  char *text = extract(start, pch);
                  tk = addTk(DOUBLE);
                  tk->d = atof(text);
                  free(text);
               } else {
                  char *text = extract(start, pch);
                  tk = addTk(INT);
                  tk->i = atoi(text);
                  free(text);
               }
            }
            else err("invalid char: %c (%d)",*pch,*pch);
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

      if(tk->code == ID || tk->code == STRING || tk->code == CHAR) {
         printf(":%s", tk->text);
      } else if (tk->code == INT) {
         printf(":%d", tk->i);
      } else if (tk->code == DOUBLE) {
         printf(":%.2f", tk->d);
      }
      printf("\n");
   }
}
