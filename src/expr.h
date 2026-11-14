/**
 * @file expr.h
 * @brief Hlavičkový soubor pro práci s výrazem (expr)
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00]
 */

#ifndef EXPR_H
#define EXPR_H
#include "ast.h"
#include "parser.h"

/**
 * @brief Zpracuje výraz. Buffer stojí před voláním na prvním prvku výrazu,
 * končí na prvním prvku po výrazu. Data_type u vytvořených uzlů zůstává NULL a
 * vytvořený podstrom patří volajícímu. Výraz končí prvním tokenem, který ho
 * nemůže prodloužit. Pokud neotevře žádne závorky, tak tam nepatří ")". Samotný
 * výraz podle specifikace nemůže pokračovat přes konec řádku.
 * @param p Parser, ze kterého se čtou tokeny
 * @param out_expr Při úspěchu obsahuje podstrom ast_node, při
 * chybě je NULL a uklízí ho funkce
 * @return Vrátí ERR_OK při úspěchu, ERR_LEXICAL (1) při lexikální chybě,
 *         ERR_SYNTAX (2) při syntaktické chybě nebo když první token nemůže
 * výraz začínat, ERR_INTERNAL (99) při chybě alokace.
 */
int parse_expr(parser_t *p, ast_node_t **out_expr);
#endif // EXPR_H