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
 * @brief Druh operandu symb instrukce IFJcode26 (spec 7.4).
 *
 * Operand určuje, ktorá vetva union v symb_t je platná.
 */
typedef enum
{
    SYMB_INT,    /**< konštanta int@... */
    SYMB_FLOAT,  /**< konštanta float@... */
    SYMB_STRING, /**< konštanta string@... */
    SYMB_NIL     /**< konštanta nil@nil, reprezentuje hodnotu () typu Unit */
} symb_kind_t;

/**
 * @brief Jeden operand symb inštrukcie IFJcode26.
 *
 * Vzniká z termu v AST, volania iba termy (2.3).
 * Platná vetva union value sa vždy určuje podľa kind.
 * Reťazce sú vypožičané z AST a symb_t ich neuvolňuje.
 */
typedef struct
{
    symb_kind_t kind;   /**< druh operandu, určuje platnú vetvu union */
    ast_builtin_t type; /**< typ hodnoty v IFJ26 (konverzia a výpis) */

    union
    {
        int64_t int_value;  /**< hodnota pre SYMB_INT */
        double float_value; /**< hodnota pre SYMB_FLOAT */
        char *string_value; /**< hodnota pre SYMB_STRING */
    } value;
} symb_t;

/**
 * @brief Vstavané funkcie jazyka IFJ26 (4).
 */
typedef enum
{
    BUILTIN_PRINT
} builtin_id_t;

/**
 * @brief Popis jednej vstavanej funkcie.
 */
typedef struct
{
    char *name;                /**< meno funkcie v IFJ26 */
    builtin_id_t id;           /**< identifikátor funkcie */
    size_t arg_count;          /**< počet argumentov */
    ast_builtin_t return_type; /**< návratový typ */
} builtin_info_t;

/**
 * @brief Stav generátoru počas prechodu AST.
 */
typedef struct
{
    ast_node_t *program;      /**< koren ast_program */
    ast_node_t *current_func; /**< prave generovana funkcia (AST_FUNC_DEF) */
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