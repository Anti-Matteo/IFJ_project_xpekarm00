/**
 * @file parser.h
 * @brief Hlavičkový soubor pro parser
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00]
 */

#ifndef PARSER_H
#define PARSER_H
#include "ast.h"
#include <stdio.h>

/**
 * @brief Neprůhledný typ parseru.
 *
 * Obsah struktury je definován v parser_internal.h a mimo parser
 * se k němu nepřistupuje. Instance se vytváří pouze funkcí parser_create.
 */
typedef struct parser parser_t;

/**
 * @brief Vytvoří a inicializuje parser nad vstupním souborem.
 *
 * Parser si interně vytvoří scanner a token buffer. Soubor nevlastní:
 * nezavírá ho a soubor musí zůstat otevřený po celou dobu života parseru.
 *
 * @param file Otevřený vstupní soubor se zdrojovým kódem IFJ26 (typicky stdin).
 * @return Ukazatel na nový parser, nebo NULL při selhání alokace
 *         (volající hlásí chybu ERR_INTERNAL).
 */
parser_t *parser_create(FILE *file);

/**
 * @brief Uvolní parser včetně jeho scanneru a token bufferu.
 *
 * Neuvolňuje AST vrácený funkcí parser_run, ten patří volajícímu.
 * Volání s NULL nic nedělá.
 *
 * @param parser Ukazatel na parser, nebo NULL.
 */
void parser_destroy(parser_t *parser);

/**
 * @brief Provede syntaktickou analýzu celého programu a sestaví AST.
 *
 * Zkontroluje prolog a zpracuje všechny definice funkcí až do konce
 * souboru. Uzlům AST nevyplňuje data_type, ten doplní sémantická analýza.
 * Pro jeden parser se volá nejvýše jednou.
 *
 * @param parser Ukazatel na parser vytvořený funkcí parser_create.
 * @param out_program Výstup: při úspěchu ukazatel na kořen AST_PROGRAM,
 *        jehož vlastnictví přechází na volajícího (uvolní ho ast_node_free).
 *        Při chybě je nastaven na NULL a rozpracovaný strom je uvolněn.
 * @return ERR_OK při úspěchu, ERR_LEXICAL (1) při lexikální chybě,
 *         ERR_SYNTAX (2) při syntaktické chybě, ERR_INTERNAL (99)
 *         při chybě alokace.
 */
int parser_run(parser_t *parser, ast_node_t **out_program);

#endif // PARSER_H