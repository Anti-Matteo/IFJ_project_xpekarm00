/**
 * @file parser_types.c
 * @brief Parsování typů pro IFJ26.
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#include "parser_internal.h"
#include "scanner.h"
#include "ast.h"
#include "errors.h"

int parse_type(parser_t *p, ast_node_t **out_type)
{
    token tok;
    *out_type = NULL;
    int result = tok_buffer_peek(0, &p->tb, &tok);

    if (result != ERR_OK)
    {
        return result;
    }

    ast_builtin_t builtin_type;
    switch (tok.type)
    {
    case TOK_KW_INT:
        builtin_type = AST_BUILTIN_INT;
        break;
    case TOK_KW_DOUBLE:
        builtin_type = AST_BUILTIN_DOUBLE;
        break;
    case TOK_KW_STRING:
        builtin_type = AST_BUILTIN_STRING;
        break;
    case TOK_KW_UNIT:
        builtin_type = AST_BUILTIN_UNIT;
        break;
    case TOK_KW_BOOLEAN:
        builtin_type = AST_BUILTIN_BOOLEAN;
        break;
    default:
        return ERR_SYNTAX;
    }

    ast_node_t *type_node = ast_node_create(tok.line, AST_TYPE_NAMED);
    if (type_node == NULL)
    {
        return ERR_INTERNAL;
    }
    type_node->type_named.builtin = builtin_type;
    type_node->type_named.name = NULL;

    tok_buffer_consume(&p->tb);
    *out_type = type_node;
    return ERR_OK;
}
