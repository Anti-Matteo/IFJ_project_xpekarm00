/**
 * @file symtable.c
 * @brief Implementace tabulky symbolů
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

#include "symtable.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/** @brief Minimální počáteční kapacita tabulky (mocnina dvou) */
#define SYMTABLE_MIN_CAPACITY 8

/** @brief Čitatel a jmenovatel maximálního faktoru zaplnění (75 %) */
#define SYMTABLE_MAX_LOAD_NUM 3
#define SYMTABLE_MAX_LOAD_DEN 4

/**
 * @brief Vnitřní struktura tabulky symbolů
 */
struct symtable {
  symbol_t **buckets;
  size_t capacity;
  size_t count;
};