/**
 * @file parser_lists.c
 * @brief Implementace parsování seznamů parametrů a argumentů pro parser.
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#include "parser_internal.h"
#include "errors.h"

int parse_params(parser_t *p, ast_node_t **out_params)
{
    token tok;
    *out_params = NULL;

    int result = tok_buffer_peek(0, &p->tb, &tok);
    if (result != ERR_OK)
    {
        return result;
    }

    if (tok.type != TOK_LPAR)
    {
        return ERR_SYNTAX;
    }
    tok_buffer_consume(&p->tb);

    ast_node_t *params_arr_node = ast_node_create(tok.line, 0, AST_ARGS_PARAMS_ARRAY);
    if (params_arr_node == NULL)
    {
        return ERR_INTERNAL;
    }

    result = tok_buffer_peek(0, &p->tb, &tok);
    if (result != ERR_OK)
    {
        ast_node_free(params_arr_node);
        return result;
    }

    if (tok.type == TOK_RPAR)
    {
        tok_buffer_consume(&p->tb);
        *out_params = params_arr_node;
        return ERR_OK;
    }

    while (true)
    {
        // start: Parse parameter name
        if (tok.type != TOK_ID)
        {
            ast_node_free(params_arr_node);
            return ERR_SYNTAX;
        }

        ast_node_t *param_node = ast_node_create(tok.line, 0, AST_PARAM);
        ast_node_t *id_node = ast_node_create(tok.line, 0, AST_ID);

        if (param_node == NULL || id_node == NULL)
        {
            ast_node_free(param_node);
            ast_node_free(id_node);
            ast_node_free(params_arr_node);
            return ERR_INTERNAL;
        }

        id_node->id.name = tok_buffer_take_str(&p->tb);
        param_node->param.variable_name = id_node;
        tok_buffer_consume(&p->tb);
        // end: Parse parameter name

        // start: Colon check
        result = tok_buffer_peek(0, &p->tb, &tok);
        if (result != ERR_OK)
        {
            ast_node_free(param_node);
            ast_node_free(params_arr_node);
            return result;
        }
        if (tok.type != TOK_COLON)
        {
            ast_node_free(param_node);
            ast_node_free(params_arr_node);
            return ERR_SYNTAX;
        }
        tok_buffer_consume(&p->tb);
        // end: Colon check

        // start: Parse parameter type
        int result_parse_type = parse_type(p, &param_node->param.declared_type);
        if (result_parse_type != ERR_OK)
        {
            ast_node_free(param_node);
            ast_node_free(params_arr_node);
            return result_parse_type;
        }

        if (!ast_node_array_add(&params_arr_node->params_args_array.list_array, param_node))
        {
            ast_node_free(param_node);
            ast_node_free(params_arr_node);
            return ERR_INTERNAL;
        }
        // end: Parse parameter type

        // start: Check for closing parenthesis or comma
        result = tok_buffer_peek(0, &p->tb, &tok);
        if (result != ERR_OK)
        {
            ast_node_free(params_arr_node);
            return result;
        }

        if (tok.type == TOK_RPAR)
        {
            tok_buffer_consume(&p->tb);
            break;
        }
        else if (tok.type == TOK_COMMA)
        {
            tok_buffer_consume(&p->tb);
            result = tok_buffer_peek(0, &p->tb, &tok);
            if (result != ERR_OK)
            {
                ast_node_free(params_arr_node);
                return result;
            }

            if (tok.type == TOK_RPAR)
            {
                if (tok.had_newline)
                {
                    tok_buffer_consume(&p->tb);
                    break;
                }
                else
                {
                    ast_node_free(params_arr_node);
                    return ERR_SYNTAX;
                }
            }
        }
        else
        {
            ast_node_free(params_arr_node);
            return ERR_SYNTAX;
        }
        // end: Check for closing parenthesis or comma
    }

    *out_params = params_arr_node;
    return ERR_OK;
}

/**
 * @brief Temporary funkce pro AST parseru, která vezme hodnotu tokenu typu INT, DOUBLE, STRING nebo ID a vrací ji jako AST uzel.
 * @param p Ukazatel na parser (obsahuje token buffer).
 * @param out_expr Ukazatel na ukazatel, do kterého se uloží vytvořený AST uzel.
 * @return ERR_OK při úspěchu, jinak ERR_SYNTAX při chybném tokenu nebo ERR_INTERNAL.
 */
static int parse_expr_stub(parser_t *p, ast_node_t **out_expr)
{
    token tok;
    *out_expr = NULL;

    int result = tok_buffer_peek(0, &p->tb, &tok);
    if (result != ERR_OK)
    {
        return result;
    }

    ast_node_t *expr_node = NULL;
    switch (tok.type)
    {
    case TOK_INT:
        expr_node = ast_node_create(tok.line, 0, AST_INT_LIT);
        if (expr_node == NULL)
        {
            return ERR_INTERNAL;
        }

        expr_node->lit_int.int_num = tok.value.int_value;
        break;

    case TOK_DOUBLE:
        expr_node = ast_node_create(tok.line, 0, AST_DOUBLE_LIT);
        if (expr_node == NULL)
        {
            return ERR_INTERNAL;
        }

        expr_node->lit_double.double_num = tok.value.double_value;
        break;

    case TOK_STRING:
        expr_node = ast_node_create(tok.line, 0, AST_STR_LIT);
        if (expr_node == NULL)
        {
            return ERR_INTERNAL;
        }

        expr_node->lit_string.string_value = tok_buffer_take_str(&p->tb);
        break;

    case TOK_ID:
        expr_node = ast_node_create(tok.line, 0, AST_ID);
        if (expr_node == NULL)
        {
            return ERR_INTERNAL;
        }

        expr_node->id.name = tok_buffer_take_str(&p->tb);
        break;
    case TOK_LPAR:
        tok_buffer_consume(&p->tb);

        result = tok_buffer_peek(0, &p->tb, &tok);
        if (result != ERR_OK)
        {
            return result;
        }
        if (tok.type != TOK_RPAR)
        {
            return ERR_SYNTAX;
        }

        expr_node = ast_node_create(tok.line, 0, AST_UNIT_LIT);
        if (expr_node == NULL)
        {
            return ERR_INTERNAL;
        }
        break;

    default:
        return ERR_SYNTAX;
    }

    tok_buffer_consume(&p->tb);
    *out_expr = expr_node;
    return ERR_OK;
}

int parse_args(parser_t *p, ast_node_array_t *out_args)
{
    token tok;

    int result = tok_buffer_peek(0, &p->tb, &tok);
    if (result != ERR_OK)
    {
        return result;
    }

    if (tok.type != TOK_LPAR)
    {
        return ERR_SYNTAX;
    }
    tok_buffer_consume(&p->tb);

    ast_node_t *args_arr_node = ast_node_create(tok.line, 0, AST_ARGS_PARAMS_ARRAY);
    if (args_arr_node == NULL)
    {
        return ERR_INTERNAL;
    }

    result = tok_buffer_peek(0, &p->tb, &tok);
    if (result != ERR_OK)
    {
        ast_node_free(args_arr_node);
        return result;
    }

    if (tok.type == TOK_RPAR)
    {
        tok_buffer_consume(&p->tb);
        if (!ast_node_array_add(out_args, args_arr_node))
        {
            ast_node_free(args_arr_node);
            return ERR_INTERNAL;
        }

        return ERR_OK;
    }

    while (true)
    {
        ast_node_t *expr_node = NULL;

        int result_parse_expr = parse_expr_stub(p, &expr_node);
        if (result_parse_expr != ERR_OK)
        {
            ast_node_free(args_arr_node);
            return result_parse_expr;
        }

        if (!ast_node_array_add(&args_arr_node->params_args_array.list_array, expr_node))
        {
            ast_node_free(expr_node);
            ast_node_free(args_arr_node);
            return ERR_INTERNAL;
        }

        result = tok_buffer_peek(0, &p->tb, &tok);
        if (result != ERR_OK)
        {
            ast_node_free(args_arr_node);
            return result;
        }

        if (tok.type == TOK_RPAR)
        {
            tok_buffer_consume(&p->tb);
            break;
        }
        else if (tok.type == TOK_COMMA)
        {
            tok_buffer_consume(&p->tb);
            result = tok_buffer_peek(0, &p->tb, &tok);
            if (result != ERR_OK)
            {
                ast_node_free(args_arr_node);
                return result;
            }

            if (tok.type == TOK_RPAR)
            {
                if (tok.had_newline)
                {
                    tok_buffer_consume(&p->tb);
                    break;
                }
                else
                {
                    ast_node_free(args_arr_node);
                    return ERR_SYNTAX;
                }
            }
        }
        else
        {
            ast_node_free(args_arr_node);
            return ERR_SYNTAX;
        }
    }

    if (!ast_node_array_add(out_args, args_arr_node))
    {
        ast_node_free(args_arr_node);
        return ERR_INTERNAL;
    }
    return ERR_OK;
}
