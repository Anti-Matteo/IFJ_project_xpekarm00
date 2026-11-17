/**
 * @file ast.c
 * @brief Implementace abstraktního syntaktického stromu (AST)
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00]
 */

#include "ast.h"
#include <stdlib.h>
#include <string.h>

/* sdílené typové uzly pro vestavěné typy
 * Pozice (row, column) je 0, protože tyto uzly nepocházejí ze zdrojáku. */
ast_node_t ast_type_int = {.kind = AST_TYPE_NAMED,
                           .type_named = {.builtin = AST_BUILTIN_INT, .name = NULL}};

ast_node_t ast_type_double = {.kind = AST_TYPE_NAMED,
                              .type_named = {.builtin = AST_BUILTIN_DOUBLE, .name = NULL}};

ast_node_t ast_type_string = {.kind = AST_TYPE_NAMED,
                              .type_named = {.builtin = AST_BUILTIN_STRING, .name = NULL}};

ast_node_t ast_type_boolean = {.kind = AST_TYPE_NAMED,
                               .type_named = {.builtin = AST_BUILTIN_BOOLEAN, .name = NULL}};

ast_node_t ast_type_unit = {.kind = AST_TYPE_NAMED,
                            .type_named = {.builtin = AST_BUILTIN_UNIT, .name = NULL}};

/** @brief Nastaví pole do prázdného stavu. */
void ast_node_array_init(ast_node_array_t *node_array)
{
    node_array->capacity = 0;
    node_array->node_count = 0;
    node_array->data_items = NULL;
}

/**
 * @brief Přidá uzel na konec pole.
 *
 * Při zaplnění se kapacita zdvojnásobí, prázdné pole začíná s kapacitou 8.
 * Struktura pole se mění až po úspěšném realloc.
 */
bool ast_node_array_add(ast_node_array_t *node_array, ast_node_t *node)
{
    size_t new_capacity = 0;
    if (node_array->capacity == node_array->node_count)
    {
        new_capacity = node_array->capacity == 0 ? 8 : node_array->capacity * 2;

        ast_node_t **new_items =
            realloc(node_array->data_items, new_capacity * sizeof(ast_node_t *));
        if (new_items == NULL)
            return false;

        node_array->data_items = new_items;
        node_array->capacity = new_capacity;
    }

    node_array->data_items[node_array->node_count] = node;
    node_array->node_count++;
    return true;
}

/** @brief Rekurzivně uvolní uzly v poli a samotné pole. */
void ast_node_array_free(ast_node_array_t *node_array)
{
    if (node_array == NULL)
        return;
    for (size_t array_position = 0; array_position < node_array->node_count; array_position++)
    {
        ast_node_free(node_array->data_items[array_position]);
    }
    free(node_array->data_items);
    ast_node_array_init(node_array);
}

/** @brief Vytvoří nový vynulovaný uzel. */
ast_node_t *ast_node_create(int row, int column, ast_kind_t kind)
{
    ast_node_t *new_node = calloc(1, sizeof(ast_node_t));
    if (new_node == NULL)
        return NULL;

    new_node->kind = kind;
    new_node->row = row;
    new_node->column = column;
    return new_node;
}

/**
 * @brief Rekurzivně uvolní uzel a jeho podstrom.
 *
 * Podle druhu uzlu uvolní potomky, pole a vlastní řetězce,
 * nakonec uzel samotný. data_type neuvolňuje.
 */
void ast_node_free(ast_node_t *node)
{
    if (node == NULL)
        return;
    switch (node->kind)
    {
    case AST_UNOP:
        ast_node_free(node->unop.operand);
        break;
    case AST_BINOP:
        ast_node_free(node->binop.right_operand);
        ast_node_free(node->binop.left_operand);
        break;
    case AST_BLOCK:
        ast_node_array_free(&node->block.statements);
        break;
    case AST_STR_LIT:
        free(node->lit_string.string_value);
        break;
    case AST_INT_LIT:
    case AST_DOUBLE_LIT:
    case AST_BOOL_LIT:
    case AST_UNIT_LIT:
        break;
    case AST_ID:
        free(node->id.name);
        break;
    case AST_TYPE_NAMED:
        free(node->type_named.name);
        break;
    case AST_VAL_DEF:
    case AST_VAR_DEF:
        ast_node_free(node->shared_def.value);
        ast_node_free(node->shared_def.declared_type);
        ast_node_free(node->shared_def.variable_name);
        break;
    case AST_ASSIGN:
        ast_node_free(node->assign.target);
        ast_node_free(node->assign.value);
        break;
    case AST_RETURN:
        ast_node_free(node->ret_node.value);
        break;
    case AST_WHILE:
        ast_node_free(node->while_loop.body);
        ast_node_free(node->while_loop.condition);
        break;
    case AST_IF:
        ast_node_free(node->if_condition.condition);
        ast_node_free(node->if_condition.then_branch);
        ast_node_free(node->if_condition.else_branch);
        break;
    case AST_EXPR_STMT:
        ast_node_free(node->expr_stmt.expression);
        break;
    case AST_ARGS_PARAMS_ARRAY:
        ast_node_array_free(&node->params_args_array.list_array);
        break;
    case AST_PROGRAM:
        ast_node_array_free(&node->program.body);
        break;
    case AST_PARAM:
        ast_node_free(node->param.declared_type);
        ast_node_free(node->param.variable_name);
        break;
    case AST_FUNC_DEF:
        ast_node_free(node->func_def.func_name);
        ast_node_array_free(&node->func_def.params_array);
        ast_node_free(node->func_def.return_type);
        ast_node_free(node->func_def.body);
        break;
    case AST_CALL:
        ast_node_array_free(&node->call.args_array);
        ast_node_free(node->call.called_expression);
        break;
    }
    free(node);
}