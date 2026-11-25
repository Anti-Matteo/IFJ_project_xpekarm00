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
#include "expr.h"

static int parse_statement(parser_t *parser, ast_node_t **out_statement);
static int parse_block(parser_t *parser, ast_node_t **out_block);
static int parse_inline_expr_or_call(parser_t *parser, ast_node_t **out_expr);
static int parse_expr_or_call(parser_t *parser, ast_node_t **out_expr);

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
    int rc;
    token tok;
    rc = tok_buffer_peek(0, &parser->tb, &tok);
    if (rc != ERR_OK)
    {
        return rc;
    }

    if (tok.type != expected_tok)
    {
        return ERR_SYNTAX;
    }

    rc = newline_check(nl, tok.had_newline);
    if (rc != ERR_OK)
    {
        return rc;
    }
    tok_buffer_consume(&parser->tb);

    return ERR_OK;
}

static int get_line(parser_t *parser, int *out_token_line)
{
    int rc;
    token tok;
    *out_token_line = 0;

    rc = tok_buffer_peek(0, &parser->tb, &tok);
    if (rc != ERR_OK)
    {
        return rc;
    }

    *out_token_line = tok.line;
    return ERR_OK;
}

static int tok_id_check(parser_t *parser, nl_mode nl, char **out_name)
{
    int rc;
    *out_name = NULL;
    token tok;
    rc = tok_buffer_peek(0, &parser->tb, &tok);
    if (rc != ERR_OK)
    {
        return rc;
    }

    if (tok.type != TOK_ID)
    {
        return ERR_SYNTAX;
    }

    rc = newline_check(nl, tok.had_newline);
    if (rc != ERR_OK)
    {
        return rc;
    }

    *out_name = tok_buffer_take_str(&parser->tb);
    tok_buffer_consume(&parser->tb);

    return ERR_OK;
}

static int parse_opt_type(parser_t *parser, ast_node_t **out_type)
{
    int rc;
    token tok;
    *out_type = NULL;

    rc = tok_buffer_peek(0, &parser->tb, &tok);
    if (rc != ERR_OK)
    {
        return rc;
    }

    if (tok.type == TOK_COLON)
    {
        rc = tok_check(parser, TOK_COLON, NL_FORBIDDEN);
        if (rc != ERR_OK)
        {
            return rc;
        }

        rc = tok_buffer_peek(0, &parser->tb, &tok);
        if (rc != ERR_OK)
        {
            return rc;
        }
        if (tok.had_newline)
        {
            rc = ERR_SYNTAX;
            return rc;
        }

        rc = parse_type(parser, out_type);
        if (rc != ERR_OK)
        {
            return rc;
        }
    }

    return ERR_OK;
}

static int parse_expr_stmt(parser_t *parser, ast_node_t **out_statement)
{
    int rc;
    int line;
    *out_statement = NULL;

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        return rc;
    }

    ast_node_t *ast_node_expr_stmt = ast_node_create(line, AST_EXPR_STMT);
    if (ast_node_expr_stmt == NULL)
    {
        rc = ERR_INTERNAL;
        goto error;
    }

    rc = parse_expr_or_call(parser, &ast_node_expr_stmt->expr_stmt.expression);
    if (rc != ERR_OK)
    {
        goto error;
    }

    *out_statement = ast_node_expr_stmt;
    return ERR_OK;

error:
    ast_node_free(ast_node_expr_stmt);
    return rc;
}
static int parse_condition(parser_t *parser, ast_node_t **out_condition)
{
    int rc;
    token tok;
    *out_condition = NULL;

    rc = tok_buffer_peek(0, &parser->tb, &tok);
    if (rc != ERR_OK)
    {
        return rc;
    }
    if (tok.had_newline)
    {
        return ERR_SYNTAX;
    }
    rc = parse_expr(parser, out_condition, false);
    if (rc != ERR_OK)
    {
        return rc;
    }
    return ERR_OK;
}

static int parse_while(parser_t *parser, ast_node_t **out_statement)
{
    int rc;
    int line;
    *out_statement = NULL;

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        return rc;
    }

    ast_node_t *ast_node_while = ast_node_create(line, AST_WHILE);
    if (ast_node_while == NULL)
    {
        rc = ERR_INTERNAL;
        goto error;
    }

    rc = tok_check(parser, TOK_KW_WHILE, NL_ALLOWED);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = parse_condition(parser, &ast_node_while->while_loop.condition);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_check(parser, TOK_KW_DO, NL_FORBIDDEN);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = parse_block(parser, &ast_node_while->while_loop.body);
    if (rc != ERR_OK)
    {
        goto error;
    }

    *out_statement = ast_node_while;
    return ERR_OK;

error:
    ast_node_free(ast_node_while);
    return rc;
}

static int parse_if(parser_t *parser, ast_node_t **out_statement)
{
    int rc;
    int line;
    *out_statement = NULL;

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        return rc;
    }

    ast_node_t *ast_node_if = ast_node_create(line, AST_IF);
    if (ast_node_if == NULL)
    {
        rc = ERR_INTERNAL;
        goto error;
    }

    rc = tok_check(parser, TOK_KW_IF, NL_ALLOWED);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = parse_condition(parser, &ast_node_if->if_condition.condition);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_check(parser, TOK_KW_THEN, NL_FORBIDDEN);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = parse_block(parser, &ast_node_if->if_condition.then_branch);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_check(parser, TOK_KW_ELSE, NL_NEEDED);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = parse_block(parser, &ast_node_if->if_condition.else_branch);
    if (rc != ERR_OK)
    {
        goto error;
    }

    *out_statement = ast_node_if;
    return ERR_OK;

error:
    ast_node_free(ast_node_if);
    return rc;
}

static int parse_assign(parser_t *parser, ast_node_t **out_statement)
{
    int rc;
    int line;
    char *target;
    ast_node_t *ast_node_assign_target = NULL;
    *out_statement = NULL;

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        return rc;
    }

    ast_node_t *ast_node_assign = ast_node_create(line, AST_ASSIGN);
    if (ast_node_assign == NULL)
    {
        rc = ERR_INTERNAL;
        goto error;
    }

    rc = tok_id_check(parser, NL_ALLOWED, &target);
    if (rc != ERR_OK)
    {
        goto error;
    }

    ast_node_assign_target = ast_node_create(line, AST_ID);
    if (ast_node_assign_target == NULL)
    {
        free(target);
        rc = ERR_INTERNAL;
        goto error;
    }
    ast_node_assign_target->id.name = target;
    ast_node_assign->assign.target = ast_node_assign_target;

    rc = tok_check(parser, TOK_ASSIGN, NL_FORBIDDEN);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = parse_inline_expr_or_call(parser, &ast_node_assign->assign.value);
    if (rc != ERR_OK)
    {
        goto error;
    }

    *out_statement = ast_node_assign;
    return ERR_OK;

error:
    ast_node_free(ast_node_assign);
    return rc;
}

static int parse_return(parser_t *parser, ast_node_t **out_statement)
{
    int rc;
    int line;
    token tok;
    *out_statement = NULL;

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        return rc;
    }

    ast_node_t *ast_node_return = ast_node_create(line, AST_RETURN);
    if (ast_node_return == NULL)
    {
        rc = ERR_INTERNAL;
        goto error;
    }

    rc = tok_check(parser, TOK_KW_RETURN, NL_ALLOWED);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_buffer_peek(0, &parser->tb, &tok);
    if (rc != ERR_OK)
    {
        goto error;
    }

    if (tok.type != TOK_SEMI && tok.type != TOK_DEDENT && !tok.had_newline)
    {
        rc = parse_inline_expr_or_call(parser, &ast_node_return->ret_node.value);
        if (rc != ERR_OK)
        {
            goto error;
        }
    }

    *out_statement = ast_node_return;
    return ERR_OK;

error:
    ast_node_free(ast_node_return);
    return rc;
}

static int parse_def(parser_t *parser, ast_kind_t kind, ast_node_t **out_statement)
{
    int rc;
    char *name;
    int line;
    *out_statement = NULL;
    ast_node_t *ast_node_def_name = NULL;
    token_type tok_type = kind == AST_VAL_DEF ? TOK_KW_VAL : TOK_KW_VAR;

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        return rc;
    }

    ast_node_t *ast_node_def = ast_node_create(line, kind);
    if (ast_node_def == NULL)
    {
        rc = ERR_INTERNAL;
        goto error;
    }

    rc = tok_check(parser, tok_type, NL_ALLOWED);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_id_check(parser, NL_FORBIDDEN, &name);
    if (rc != ERR_OK)
    {
        goto error;
    }

    ast_node_def_name = ast_node_create(line, AST_ID);
    if (ast_node_def_name == NULL)
    {
        free(name);
        rc = ERR_INTERNAL;
        goto error;
    }
    ast_node_def_name->id.name = name;
    ast_node_def->shared_def.variable_name = ast_node_def_name;

    rc = parse_opt_type(parser, &ast_node_def->shared_def.declared_type);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_check(parser, TOK_ASSIGN, NL_FORBIDDEN);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = parse_inline_expr_or_call(parser, &ast_node_def->shared_def.value);
    if (rc != ERR_OK)
    {
        goto error;
    }

    *out_statement = ast_node_def;
    return ERR_OK;
error:
    ast_node_free(ast_node_def);
    return rc;
}

static int parse_statement(parser_t *parser, ast_node_t **out_statement)
{
    int rc;
    token tok;
    *out_statement = NULL;

    rc = tok_buffer_peek(0, &parser->tb, &tok);
    if (rc != ERR_OK)
    {
        return rc;
    }

    switch (tok.type)
    {
    case TOK_KW_VAL:
        return parse_def(parser, AST_VAL_DEF, out_statement);
    case TOK_KW_VAR:
        return parse_def(parser, AST_VAR_DEF, out_statement);
    case TOK_KW_RETURN:
        return parse_return(parser, out_statement);
    case TOK_ID:
        rc = tok_buffer_peek(1, &parser->tb, &tok);
        if (rc != ERR_OK)
        {
            return rc;
        }
        if (tok.type == TOK_ASSIGN)
        {
            return parse_assign(parser, out_statement);
        }
        else
        {
            return parse_expr_stmt(parser, out_statement);
        }
    case TOK_KW_IF:
        return parse_if(parser, out_statement);
    case TOK_KW_WHILE:
        return parse_while(parser, out_statement);

    default:
        return parse_expr_stmt(parser, out_statement);
    }
}

static int parse_block(parser_t *parser, ast_node_t **out_block)
{
    int rc;
    int line;
    *out_block = NULL;
    token tok;

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        return rc;
    }

    ast_node_t *ast_node_block = ast_node_create(line, AST_BLOCK);
    if (ast_node_block == NULL)
    {
        rc = ERR_INTERNAL;
        goto error;
    }

    rc = tok_check(parser, TOK_INDENT, NL_ALLOWED);
    if (rc != ERR_OK)
    {
        goto error;
    }

    while (true)
    {
        ast_node_t *statement = NULL;
        rc = parse_statement(parser, &statement);
        if (rc != ERR_OK)
        {
            goto error;
        }

        bool add_to_array_return = ast_node_array_add(&ast_node_block->block.statements, statement);
        if (!add_to_array_return)
        {
            ast_node_free(statement);
            rc = ERR_INTERNAL;
            goto error;
        }

        rc = tok_buffer_peek(0, &parser->tb, &tok);
        if (rc != ERR_OK)
        {
            goto error;
        }

        if (tok.type == TOK_DEDENT)
        {
            break;
        }
        else if (tok.type == TOK_SEMI)
        {
            rc = tok_check(parser, TOK_SEMI, NL_FORBIDDEN);
            if (rc != ERR_OK)
            {
                goto error;
            }

            rc = tok_buffer_peek(0, &parser->tb, &tok);
            if (rc != ERR_OK)
            {
                goto error;
            }

            if (tok.type == TOK_DEDENT)
            {
                break;
            }
            else
            {
                continue;
            }
        }
        else if (tok.had_newline)
        {
            continue;
        }
        else
        {
            rc = ERR_SYNTAX;
            goto error;
        }
    }

    rc = tok_check(parser, TOK_DEDENT, NL_ALLOWED);
    if (rc != ERR_OK)
    {
        goto error;
    }

    *out_block = ast_node_block;
    return ERR_OK;

error:
    ast_node_free(ast_node_block);
    return rc;
}

static int parse_expr_or_call(parser_t *parser, ast_node_t **out_expr)
{
    int rc;
    *out_expr = NULL;
    ast_node_t *ast_node_call = NULL;
    token tok0;

    rc = tok_buffer_peek(0, &parser->tb, &tok0);
    if (rc != ERR_OK)
    {
        goto error;
    }

    if (tok0.type == TOK_ID)
    {
        token tok1;
        rc = tok_buffer_peek(1, &parser->tb, &tok1);
        if (rc != ERR_OK)
        {
            return rc;
        }

        if (tok1.type == TOK_LPAR)
        {
            if (tok1.had_newline)
            {
                rc = ERR_SYNTAX;
                goto error;
            }

            ast_node_call = ast_node_create(tok0.line, AST_CALL);
            if (ast_node_call == NULL)
            {
                rc = ERR_INTERNAL;
                goto error;
            }

            char *name;
            rc = tok_id_check(parser, NL_ALLOWED, &name);
            if (rc != ERR_OK)
            {
                goto error;
            }

            ast_node_t *ast_node_called_expression = ast_node_create(tok0.line, AST_ID);
            if (ast_node_called_expression == NULL)
            {
                free(name);
                rc = ERR_INTERNAL;
                goto error;
            }

            ast_node_called_expression->id.name = name;
            ast_node_call->call.called_expression = ast_node_called_expression;

            ast_node_t *args = NULL;
            rc = parse_args(parser, &args);
            if (rc != ERR_OK)
            {
                goto error;
            }

            bool add_to_array_return = ast_node_array_add(&ast_node_call->call.args_array, args);
            if (!add_to_array_return)
            {
                ast_node_free(args);
                rc = ERR_INTERNAL;
                goto error;
            }

            *out_expr = ast_node_call;
            return ERR_OK;
        }
    }

    return parse_expr(parser, out_expr, false);

error:
    ast_node_free(ast_node_call);
    return rc;
}

static int parse_inline_expr_or_call(parser_t *parser, ast_node_t **out_expr)
{
    int rc;
    *out_expr = NULL;
    token tok;
    rc = tok_buffer_peek(0, &parser->tb, &tok);
    if (rc != ERR_OK)
    {
        return rc;
    }

    rc = newline_check(NL_FORBIDDEN, tok.had_newline);
    if (rc != ERR_OK)
    {
        return rc;
    }

    return parse_expr_or_call(parser, out_expr);
}

static int parse_function_body(parser_t *parser, ast_node_t **out_body)
{
    int rc;
    *out_body = NULL;
    token tok;

    rc = tok_buffer_peek(0, &parser->tb, &tok);
    if (rc != ERR_OK)
    {
        return rc;
    }

    if (tok.type == TOK_INDENT)
    {
        rc = parse_block(parser, out_body);
        if (rc != ERR_OK)
        {
            return rc;
        }
    }
    else
    {
        rc = parse_inline_expr_or_call(parser, out_body);
        if (rc != ERR_OK)
        {
            return rc;
        }
    }

    return ERR_OK;
}

static int parse_function(parser_t *parser, token_type tok_type, ast_node_t **out_func)
{
    int rc;
    int line;
    char *name;
    *out_func = NULL;

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        return rc;
    }

    ast_node_t *ast_node_func = ast_node_create(line, AST_FUNC_DEF);
    if (ast_node_func == NULL)
    {
        return ERR_INTERNAL;
    }

    if (tok_type == TOK_MAIN)
    {
        rc = tok_check(parser, TOK_MAIN, NL_NEEDED);
        if (rc != ERR_OK)
        {
            goto error;
        }

        rc = tok_check(parser, TOK_KW_DEF, NL_ALLOWED);
        if (rc != ERR_OK)
        {
            goto error;
        }
        ast_node_func->func_def.is_main = true;
    }
    else
    {
        rc = tok_check(parser, TOK_KW_DEF, NL_NEEDED);
        if (rc != ERR_OK)
        {
            goto error;
        }
    }

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_id_check(parser, NL_FORBIDDEN, &name);
    if (rc != ERR_OK)
    {
        goto error;
    }

    ast_node_t *ast_node_func_name = ast_node_create(line, AST_ID);
    if (ast_node_func_name == NULL)
    {
        free(name);
        rc = ERR_INTERNAL;
        goto error;
    }
    ast_node_func_name->id.name = name;
    ast_node_func->func_def.func_name = ast_node_func_name;

    ast_node_t *params = NULL;
    rc = parse_params(parser, &params);
    if (rc != ERR_OK)
    {
        goto error;
    }

    bool add_to_array_return = ast_node_array_add(&ast_node_func->func_def.params_array, params);
    if (!add_to_array_return)
    {
        ast_node_free(params);
        rc = ERR_INTERNAL;
        goto error;
    }

    rc = parse_opt_type(parser, &ast_node_func->func_def.return_type);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_check(parser, TOK_ASSIGN, NL_FORBIDDEN);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = parse_function_body(parser, &ast_node_func->func_def.body);
    if (rc != ERR_OK)
    {
        goto error;
    }

    *out_func = ast_node_func;
    return ERR_OK;

error:
    ast_node_free(ast_node_func);
    return rc;
}

int parser_run(parser_t *parser, ast_node_t **out_program)
{
    int rc;
    int line;
    char *name;
    *out_program = NULL;
    ast_node_t *ast_node_program = NULL;
    //----------Prolog check----------

    rc = get_line(parser, &line);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_check(parser, TOK_KW_IMPORT, NL_ALLOWED);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_id_check(parser, NL_FORBIDDEN, &name);
    if (rc != ERR_OK)
    {
        goto error;
    }

    if (strcmp(name, "ifj26") != 0)
    {
        free(name);
        return ERR_SYNTAX;
    }
    free(name);

    rc = tok_check(parser, TOK_PERIOD, NL_FORBIDDEN);
    if (rc != ERR_OK)
    {
        goto error;
    }

    rc = tok_check(parser, TOK_STAR, NL_FORBIDDEN);
    if (rc != ERR_OK)
    {
        goto error;
    }

    ast_node_program = ast_node_create(line, AST_PROGRAM);
    if (ast_node_program == NULL)
    {
        return ERR_INTERNAL;
    }

    //----------function check----------
    while (true)
    {
        token tok;

        rc = tok_buffer_peek(0, &parser->tb, &tok);
        if (rc != ERR_OK)
        {
            goto error;
        }

        if (tok.type != TOK_MAIN && tok.type != TOK_KW_DEF)
        {
            break;
        }

        ast_node_t *func = NULL;
        rc = parse_function(parser, tok.type, &func);
        if (rc != ERR_OK)
        {
            goto error;
        }

        bool add_to_array_return = ast_node_array_add(&ast_node_program->program.body, func);
        if (!add_to_array_return)
        {
            ast_node_free(func);
            rc = ERR_INTERNAL;
            goto error;
        }
    }

    // End of file check
    rc = tok_check(parser, TOK_EOF, NL_ALLOWED);
    if (rc != ERR_OK)
    {
        goto error;
    }

    *out_program = ast_node_program;

    return ERR_OK;
error:
    ast_node_free(ast_node_program);
    return rc;
}
