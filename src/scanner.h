/**
 * @file scanner.h
 * @brief Hlavičkový soubor pro lexikální analyzátor
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#ifndef SCANNER_H
#define SCANNER_H
#include <stdbool.h>

/**
 * @brief Typ tokenu, včetně klíčových slov.
 */
typedef enum
{
    TOK_ID,
    TOK_INT,
    TOK_DOUBLE,
    TOK_STRING,
    TOK_NEWLINE,
    TOK_EOF,
    TOK_INDENT,
    TOK_DEDENT,
    TOK_LPAR,
    TOK_RPAR,
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_EQ,
    TOK_NEQ,
    TOK_LE,
    TOK_GE,
    TOK_ELESS,
    TOK_EGREATER,
    TOK_COMMA,
    TOK_ASSIGN,
    TOK_COLON,
    TOK_SEMI,
    TOK_PERIOD,
    TOK_MAIN,
    TOK_KW_DEF,
    TOK_KW_DO,
    TOK_KW_DOUBLE,
    TOK_KW_ELSE,
    TOK_KW_IF,
    TOK_KW_IMPORT,
    TOK_KW_INT,
    TOK_KW_RETURN,
    TOK_KW_STRING,
    TOK_KW_THEN,
    TOK_KW_UNIT,
    TOK_KW_VAL,
    TOK_KW_VAR,
    TOK_KW_WHILE,

    /* Klíčová slova pod čarou */
    TOK_KW_BOOLEAN,
    TOK_KW_CASE,
    TOK_KW_CLASS,
    TOK_KW_EXTENSION,
    TOK_KW_FOR,
    TOK_KW_LIST,
    TOK_KW_MATCH,
    TOK_KW_TYPE,
} token_type;

/**
 * @brief Struktura pro jeden token.
 */
typedef struct
{
    token_type type;
    char *value;
    int line;
} token;

/**
 * @brief Struktura pro scanner.
 */
typedef struct
{
    token current_token;
    int line_count;
} scanner;

int get_next_token(scanner *sc, token *tok);
#endif
