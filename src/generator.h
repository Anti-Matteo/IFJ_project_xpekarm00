/**
 * @file generator.h
 * @brief Hlavičkový súbor pre generátor cielového kódu IFJcode26
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Patrik Čierňava [xciernp00]
 */

#ifndef GENERATOR_H
#define GENERATOR_H

#include "ast.h"
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Stav generátoru počas prechodu AST.
 */
typedef struct {
  ast_node_t *program; // koren ast_program
  ast_node_t *current_func; // prave generovana funkcia (AST_FUNC_DEF)
} generator_t;

/**
 * @brief Vygeneruje kód v jazyku IFJcode26 pre celý program.
 *
 * Kód vypisuje na štandardný výstup.
 *
 * @param program Koreň AST typu AST_PROGRAM.
 * @return ERR_OK pri úspechu, ERR_INTERNAL pri AST, ktoré neodpovedá základnému zadaniu.
 */
int generate_code(ast_node_t *program);
#endif // GENERATOR_H