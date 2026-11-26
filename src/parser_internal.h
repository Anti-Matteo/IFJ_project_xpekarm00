/**
 * @file parser_internal.h
 * @brief Interní hlavičkový soubor pro parser.
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00], Šimon Špaček [xspaces00]
 */

#ifndef PARSER_INTERNAL_H
#define PARSER_INTERNAL_H

#include "ast.h"
#include "parser.h"
#include "scanner.h"
#define TOKEN_BUFFER_CAP 2

/**
 * @brief Struktura pro buffer tokenů.
 * Obsahuje scanner, pole tokenů, index hlavy a počet tokenů v
 * bufferu.
 */
typedef struct
{
    scanner sc;
    token buf[TOKEN_BUFFER_CAP];
    size_t head;
    size_t count;
} token_buffer;

/**
 * @brief Struktura pro parser.
 * Obsahuje buffer tokenů.
 */
struct parser
{
    token_buffer tb;
};

/**
 * @brief Inicializuje buffer tokenů. Inicializuje scanner_init
 * @param tb Ukazatel na buffer tokenů.
 * @param file file buffer nevlastní ani nezavírá.
 */
void tok_buffer_init(token_buffer *tb, FILE *file);

/**
 * @brief Zruší buffer tokenů a uvolní paměť. Zavolá scanner_destroy. Nezavírá
 * file, musí zavřít volající.
 * @param tb Ukazatel na buffer tokenů.
 */
void tok_buffer_destroy(token_buffer *tb);

/**
 * @brief Načte další token do bufferu.
 * Token je z bufferu pouze zapůjčený a jeho obsah (včetně ukazatele na řetězec)
 * platí pouze do dalšího zavolání tok_buffer_consume.
 * Řetězec z tokenu nikdy neuvolňuj (hrozí Double Free), pokud si ho chceš
 * ponechat pro AST, převezmi jeho vlastnictví výhradně přes
 * tok_buffer_take_str.
 * @param index Index tokenu v bufferu (0 = aktuální, 1 = další).
 * @param tb Ukazatel na buffer tokenů.
 * @param tok Ukazatel na token, do kterého se uloží načtený token.
 * @return ERR_OK při úspěchu, ERR_INTERNAL při indexu mimo kapacitu bufferu,
 * jinak chybový kód.
 */
int tok_buffer_peek(size_t index, token_buffer *tb, token *tok);

/**
 * @brief Odstraní první token z bufferu.
 * @param tb Ukazatel na buffer tokenů.
 */
void tok_buffer_consume(token_buffer *tb);

/**
 * @brief Pomocná funkce pro AST parseru, která vezme hodnotu tokenu typu STRING
 * nebo ID a vrací ji. Hodnota v tokenu se nastaví na NULL aby ji consume
 * neuvolnil. Danou hodnotu je nutné uvolnit po použití, odpovědnost přebírá
 * AST.
 * @param tb Ukazatel na buffer tokenů.
 * @return Ukazatel na string s hodnotou tokenu, nebo NULL, když je buffer
 * prázdný, když token není TOK_ID nebo TOK_STRING nebo byl jeho řetězec už
 * převzat
 */
char *tok_buffer_take_str(token_buffer *tb);

/**
 * @brief Parsuje typ z token bufferu a vrací AST uzel typu AST_TYPE_NAMED. Při
 * úspěchu je aktuální token v bufferu zkonzumován.
 * @param p Ukazatel na parser.
 * @param out_type Ukazatel na ukazatel, do kterého se uloží vytvořený AST uzel.
 * Při chybě je NULL
 * @return ERR_OK při úspěchu, jinak ERR_SYNTAX při chybném typu, při lexikální chybě ERR_LEXICAL
 * nebo ERR_INTERNAL při chybě ve vytváření nového uzlu.
 */
int parse_type(parser_t *p, ast_node_t **out_type);

/**
 * @brief Parsuje jeden seznam parametrů z definice funkce (např. `(a: Int, b: String)` nebo `()`).
 *
 * Vytvoří a vrátí AST uzel typu AST_ARGS_PARAMS_ARRAY. Pokud je seznam prázdný `()`,
 * uzel se vytvoří, ale jeho vnitřní list_array zůstane prázdný.
 *
 * DŮLEŽITÉ PRO PARSER :
 * Funkce předpokládá, že aktuální token v bufferu (na indexu 0) je otevírací závorka '('.
 * Funkce tuto závorku sama zkontroluje a zkonzumuje, následně zpracuje všechny parametry
 * a na konci úspěšně zkonzumuje i uzavírací závorku ')'.
 *
 * @param p Ukazatel na parser (obsahuje token buffer).
 * @param out_params Výstupní parametr, do kterého se uloží vytvořený uzel (při chybě se nastaví na
 * NULL).
 * @return ERR_OK při úspěchu, ERR_SYNTAX při chybné syntaxi při lexikální chybě ERR_LEXICAL, jinak
 * ERR_INTERNAL.
 */
int parse_params(parser_t *p, ast_node_t **out_params);

/**
 * @brief Parsuje jeden seznam argumentů z volání funkce (např. `(10, "test", x)` nebo `()`).
 *
 * Vytvoří a vrátí AST uzel typu AST_ARGS_PARAMS_ARRAY. Pokud je seznam prázdný `()`,
 * uzel se vytvoří, ale jeho vnitřní list_array zůstane prázdný.
 *
 * DŮLEŽITÉ PRO PARSER :
 * Funkce předpokládá, že aktuální token v bufferu (na indexu 0) je otevírací závorka '('.
 * Funkce tuto závorku sama zkontroluje a zkonzumuje, následně zpracuje všechny argumenty
 * a na konci úspěšně zkonzumuje i uzavírací závorku ')'.
 *
 * Funkce je volaná v parse_call v expr.c (vzájemná rekurze) a argumenty parsuje s in_parens =
 * true; kvůli: konec řádku uvnitř závorek výraz neukončuje (spec 1.2). Po návratu buffer stojí na
 * prvním tokenu za ')'
 *
 * @param p Ukazatel na parser (obsahuje token buffer).
 * @param out_args Výstupní parametr, do kterého se uloží vytvořený uzel (při chybě se nastaví na
 * NULL).
 * @return ERR_OK při úspěchu, ERR_SYNTAX při chybné syntaxi, při lexikální chybě ERR_LEXICAL, jinak
 * ERR_INTERNAL.
 */
int parse_args(parser_t *p, ast_node_t **out_args);
#endif // PARSER_INTERNAL_H
