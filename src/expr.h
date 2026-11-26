/**
 * @file expr.h
 * @brief Hlavičkový soubor pro zpracování výrazů (precedenční analýza)
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00]
 */

#ifndef EXPR_H
#define EXPR_H
#include "ast.h"
#include "parser.h"
#include <stdbool.h>

/**
 * @brief Zpracuje jeden výraz precedenční analýzou a sestaví jeho podstrom AST.
 *
 * Před voláním stojí token buffer na prvním tokenu výrazu. Po návratu stojí
 * na prvním tokenu za výrazem, tedy na ukončujícím tokenu (např. then, do,
 * ',' nebo ')'), který funkce nespotřebuje a ponechá v bufferu pro volajícího.
 *
 * Výraz končí:
 * - prvním tokenem, který výraz nemůže prodloužit,
 * - tokenem ')' bez odpovídající '(' uvnitř výrazu,
 * - před tokenem s had_newline == true (výraz nepokračuje přes konec řádku,
 *   spec 1.2), pokud není in_parens == true.
 *
 * Volání funkce `id(args)(args)…` je operand výrazu (uzel AST_CALL). Každý
 * seznam argumentů je jeden uzel AST_ARGS_PARAMS_ARRAY v call.args_array,
 * seznamy zpracuje parse_args.
 *
 * Vytvořeným uzlům funkce ponechává data_type NULL, doplní ho sémantická
 * analýza.
 *
 * @param p Parser, ze kterého se čtou tokeny.
 * @param out_expr Výstup: při úspěchu kořen podstromu výrazu, jehož
 *        vlastnictví přechází na volajícího. Při chybě je nastaven na NULL
 *        a rozpracovaný podstrom uvolní funkce sama.
 * @param in_parens true, pokud výraz leží uvnitř závorek volání.
 * @return ERR_OK při úspěchu,
 *         ERR_LEXICAL (1) při lexikální chybě ve vstupu (předává se ze scanneru),
 *         ERR_SYNTAX (2) při chybné syntaxi výrazu, včetně případu, kdy
 *         první token nemůže výraz začínat (prázdný výraz),
 *         ERR_INTERNAL (99) při chybě alokace.
 */
int parse_expr(parser_t *p, ast_node_t **out_expr, bool in_parens);

#endif // EXPR_H