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
#include <stdio.h>

/**
 * @brief Typ tokenu, včetně klíčových slov.
 */
typedef enum
{
    TOK_ID,
    TOK_INT,
    TOK_DOUBLE,
    TOK_STRING,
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
    TOK_LT,
    TOK_GT,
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

typedef union
{
    int int_value;
    double double_value;
    char *string_value;
    char *id_value;
} tok_value;

/**
 * @brief Struktura pro jeden token.
 */
typedef struct
{
    token_type type;
    tok_value value;
    bool had_newline;
    int line;
} token;

/**
 * @brief Flag přístupu k novému řádku nastavovaný parserem.
 */
typedef enum
{
    NL_MAY,
    NL_MUST,
    NL_MUST_NOT
} nl_mode;

/**
 * @brief Struktura pro scanner.
 */
typedef struct
{
    token current_token;
    FILE *file;
    int paren_depth;
    int line_count;
    int dedent_count;
    bool at_line_start;
    int *indent_stack;
    int indent_top;
    int indent_cap;
    nl_mode nl_mode;
    bool seen_newline;
    bool seen_newline_in_parens;
} scanner;

/**
 * @brief Struktura pro dynamický řetězec.
 */
typedef struct
{
    char *data; /* vždy zakončeno '\0' (po úspěšném init) */
    size_t len; /* počet znaků bez '\0' */
    size_t cap; /* alokovaná velikost včetně místa pro '\0' */
} dstring;

/**
 * @brief Inicializuje scanner.
 * @param sc Ukazatel na scanner.
 */
void scanner_init(scanner *sc, FILE *file);

/**
 * @brief Uvolní paměť alokovanou pro scanner.
 * @param sc Ukazatel na scanner.
 */
void scanner_destroy(scanner *sc);

/**
 * @brief Nastaví režim nového řádku.
 * @param sc Ukazatel na scanner.
 * @param mode Režim nového řádku.
 */
void scanner_set_nl_mode(scanner *sc, nl_mode mode);

/**
 * @brief Funkce vracející následující token ze souboru.
 * @param sc Ukazatel na scanner.
 * @param tok Ukazatel na token, do kterého se uloží následující token.
 * @return 0 při úspěchu, jinak chybový kód.
 */
int get_next_token(scanner *sc, token *tok);

/**
 * @brief Funkce pro kontrolu, zda je identifikátor klíčovým slovem.
 * @param id Identifikátor.
 * @param type Ukazatel na typ tokenu, do kterého se uloží typ klíčového slova.
 * @return true, pokud je identifikátor klíčovým slovem, jinak false.
 */
bool is_keyword(const char *id, token_type *type);

/**
 * @brief Inicializuje prázdný řetězec.
 * @return true při úspěchu, false při selhání alokace (volající hlásí chybu 99).
 */
bool dstr_init(dstring *s);

/** @brief Uvolní paměť a vynuluje strukturu. Bezpečné volat opakovaně. */
void dstr_free(dstring *s);

/**
 * @brief Připojí jeden znak.
 * @return true při úspěchu, false při selhání alokace (řetězec zůstane nezměněn).
 */
bool dstr_push(dstring *s, char c);

/**
 * @brief Předá vlastnictví bufferu volajícímu a řetězec znovu inicializuje.
 * @return alokovaný řetězec (volající ho uvolní pomocí free), nebo NULL při chybě.
 */
char *dstr_take(dstring *s);

#endif
