/**
 * @file semantic.c
 * @brief Implementace sémantické analýzy, pomocí dvojtého průchodu AST.
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#include "semantic.h"
#include "symtable.h"

static ast_node_t *type_to_ast_node(type_t type)
{
    switch (type)
    {
    case TYPE_INT:
        return &ast_type_int;
    case TYPE_DOUBLE:
        return &ast_type_double;
    case TYPE_STRING:
        return &ast_type_string;
    case TYPE_BOOL:
        return &ast_type_boolean;
    case TYPE_UNIT:
        return &ast_type_unit;
    default:
        return NULL;
    }
}

static type_t ast_node_to_type(const ast_node_t *type_node)
{
    if (type_node == NULL || type_node->kind != AST_TYPE_NAMED)
    {
        return TYPE_UNKNOWN;
    }

    switch (type_node->type_named.builtin)
    {
    case AST_BUILTIN_INT:
        return TYPE_INT;
    case AST_BUILTIN_DOUBLE:
        return TYPE_DOUBLE;
    case AST_BUILTIN_STRING:
        return TYPE_STRING;
    case AST_BUILTIN_BOOLEAN:
        return TYPE_BOOL;
    case AST_BUILTIN_UNIT:
        return TYPE_UNIT;
    default:
        return TYPE_UNKNOWN;
    }
}

int semantic_run(ast_node_t *program)
{
}