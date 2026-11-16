/**
 * @file parser.c
 * @brief Implementace parseru
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00]
 */

#include <stdlib.h>
#include <string.h>
#include "parser_internal.h"
#include "errors.h"

typedef enum
{
    NL_FORBIDDEN,
    NL_ALLOWED,
    NL_NEEDED
} nl_mode;

parser_t *parser_create(FILE *file)
{
    parser_t *parser = calloc(1, sizeof(parser_t));
    if (parser == NULL)
    {
        return NULL;
    }
    tok_buffer_init(&parser->tb, file);
    return parser;
}

void parser_destroy(parser_t *parser)
{
    if (parser != NULL)
    {
        tok_buffer_destroy(&parser->tb);
        free(parser);
    }
}

static int newline_check(nl_mode nl, bool had_newline)
{
    if (nl == NL_FORBIDDEN && had_newline)
    {
        return ERR_SYNTAX;
    }
    else if (nl == NL_NEEDED && !had_newline)
    {
        return ERR_SYNTAX;
    }
    else
    {
        return ERR_OK;
    }
}

static int tok_check(parser_t *parser, token_type expected_tok, nl_mode nl)
{
    token tok;
    int peek_result = tok_buffer_peek(0, &parser->tb, &tok);
    if (peek_result != ERR_OK)
    {
        return peek_result;
    }
    if (tok.type != expected_tok)
    {
        return ERR_SYNTAX;
    }
    int newline_check_result = newline_check(nl, tok.had_newline);
    if (newline_check_result)
    {
        return newline_check_result;
    }
    tok_buffer_consume(&parser->tb);

    return ERR_OK;
}

static int tok_id_check(parser_t *parser, nl_mode nl, char **out_name)
{
    *out_name = NULL;
    token tok;
    int peek_result = tok_buffer_peek(0, &parser->tb, &tok);
    if (peek_result != ERR_OK)
    {
        return peek_result;
    }
    if (tok.type != TOK_ID)
    {
        return ERR_SYNTAX;
    }
    int newline_check_result = newline_check(nl, tok.had_newline);
    if (newline_check_result)
    {
        return newline_check_result;
    }

    *out_name = tok_buffer_take_str(&parser->tb);
    tok_buffer_consume(&parser->tb);

    return ERR_OK;
}

int parser_run(parser_t *parser, ast_node_t **out_program)
{
    *out_program = NULL;
    //-----1-----
    int prolog_check_ret = tok_check(parser, TOK_KW_IMPORT, NL_ALLOWED);
    if (prolog_check_ret != ERR_OK)
    {
        return prolog_check_ret;
    }

    char *name;
    prolog_check_ret = tok_id_check(parser, NL_FORBIDDEN, &name);
    if (prolog_check_ret != ERR_OK)
    {
        return prolog_check_ret;
    }

    if (strcmp(name, "ifj26") != 0)
    {
        free(name);
        return ERR_SYNTAX;
    }
    free(name);

    prolog_check_ret = tok_check(parser, TOK_PERIOD, NL_FORBIDDEN);
    if (prolog_check_ret != ERR_OK)
    {
        return prolog_check_ret;
    }

    prolog_check_ret = tok_check(parser, TOK_STAR, NL_FORBIDDEN);
    if (prolog_check_ret != ERR_OK)
    {
        return prolog_check_ret;
    }

    prolog_check_ret = tok_check(parser, TOK_EOF, NL_ALLOWED);
    if (prolog_check_ret != ERR_OK)
    {
        return prolog_check_ret;
    }

    ast_node_t *ast_node = ast_node_create(1, 0, AST_PROGRAM);
    if (ast_node == NULL)
    {
        return ERR_INTERNAL;
    }
    *out_program = ast_node;

    return ERR_OK;
}
