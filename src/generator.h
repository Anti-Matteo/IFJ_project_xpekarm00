/**
 * @file generator.h
 * @brief Hlavičkový súbor pre generátor cielového kódu IFJcode26
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Patrik Čierňava [xciernp00]
 */

/**
 * AI: popis o používaní AI je v generator.c
 */

#ifndef GENERATOR_H
#define GENERATOR_H

#include "ast.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Druh operandu symb instrukce IFJcode26 (7.4).
 *
 * Operand určuje, ktorá vetva union v symb_t je platná.
 */
typedef enum
{
    SYMB_VAR,    /**< premenná LF@meno$id */
    SYMB_INT,    /**< konštanta int@... */
    SYMB_FLOAT,  /**< konštanta float@... */
    SYMB_STRING, /**< konštanta string@... */
    SYMB_BOOL,   /**< konštanta bool@true alebo bool@false */
    SYMB_NIL     /**< konštanta nil@nil, reprezentuje hodnotu () typu Unit */
} symb_kind_t;

/**
 * @brief Jeden operand symb inštrukcie IFJcode26.
 *
 * Vzniká z termu v AST (literál alebo premenná), z ktorého sa
 * vygeneruje PUSHS. Argumenty volaní sú výrazy (5.1),
 * vyhodnocujú sa cez gen_expr.
 * Platná vetva union value sa vždy určuje podľa kind.
 * Reťazce sú vypožičané z AST a symb_t ich neuvolňuje.
 */
typedef struct
{
    symb_kind_t kind; /**< druh operandu, určuje platnú vetvu union */
    union
    {
        struct
        {
            char *name;     /**< meno premennej v zdrojovom kóde */
            int id;         /**< číslo definície, 0 = parameter funkcie */
        } var;              /**< hodnota pre SYMB_VAR */
        int64_t int_value;  /**< hodnota pre SYMB_INT */
        double float_value; /**< hodnota pre SYMB_FLOAT */
        char *string_value; /**< hodnota pre SYMB_STRING */
        bool bool_value;    /**< hodnota pre SYMB_BOOL */
    } value;
} symb_t;

/**
 * @brief Záznam o jednej viditeľnej premennej.
 *
 * Premenná zo zdroja sa v cieľovom kóde volá LF@meno$id. Každá definícia
 * premennej dostane v rámci funkcie iné id, takže všetky premenné
 * (2.2) majú v cieľovom kóde rôzne mená.
 */
typedef struct
{
    char *name;         /**< meno v zdrojovom kóde (vypožičané z AST) */
    int id;             /**< číslo definície, 0 = parameter funkcie */
    ast_builtin_t type; /**< typ premennej */
} gen_var_t;

/**
 * @brief Vstavané funkcie jazyka IFJ26 (4).
 */
typedef enum
{
    BUILTIN_PRINT,
    BUILTIN_READ_LINE,
    BUILTIN_READ_INT,
    BUILTIN_READ_DOUBLE,
    BUILTIN_TO_STR,
    BUILTIN_TO_INT,
    BUILTIN_STR_LENGTH,
    BUILTIN_CHR,
    BUILTIN_SUB_STR,
    BUILTIN_ORD,
    BUILTIN_READ_BOOLEAN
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
 *
 * Pole vars funguje ako zásobník: pri vstupe do bloku si generátor
 * zapamätá var_count a pri výstupe ho vráti späť, tým zabudne premenné
 * definované v bloku. Premenné sa hľadajú od konca poľa, takže sa vždy
 * nájde tá najvnútornejšia.
 */
typedef struct
{
    ast_node_t *program;      /**< koren ast_program */
    ast_node_t *current_func; /**< prave generovana funkcia (AST_FUNC_DEF) */
    gen_var_t *vars;          /**< práve viditeľné premenné */
    size_t var_count;         /**< počet platných záznamov vo vars */
    size_t var_capacity;      /**< počet záznamov, pre ktoré je miesto */
    int next_var_id;          /**< id pre ďalšiu definíciu premennej */
    int next_label_id;        /**< id pre ďalšie unikátne návestie */
} generator_t;

/**
 * @brief Vygeneruje kód v jazyku IFJcode26 pre celý program.
 *
 * Kód vypisuje na štandardný výstup.
 *
 * @param program Koreň AST typu AST_PROGRAM.
 * @return ERR_OK pri úspechu, ERR_INTERNAL pri chybe alokácie
 * alebo AST, ktoré neodpovedá zadaniu.
 */
int generate_code(ast_node_t *program);
#endif // GENERATOR_H