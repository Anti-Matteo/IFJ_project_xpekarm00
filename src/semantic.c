/**
 * @file semantic.c
 * @brief Implementace sémantické analýzy.
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00], Šimon Maňásek [xmanass00], Matouš Pekař [xpekarm00]
 */

#include "semantic.h"
#include "errors.h"
#include "scope.h"
#include "symtable.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

#include <assert.h>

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

/**
 * @brief Přepíše jméno v uzlu AST_ID na tvar "puvodni_jmeno$uid".
 *
 * Uvolní původní řetězec v id_node->id.name a nahradí ho nově alokovaným.
 * V tabulce symbolů zůstává původní jméno beze změny.
 *
 * @param id_node Uzel druhu AST_ID (nesmí být NULL).
 * @param uid Unikátní identifikátor symbolu z tabulky symbolů.
 * @return ERR_OK při úspěchu, ERR_INTERNAL při selhání alokace.
 */
static int sem_rename_id_with_uid(ast_node_t *id_node, size_t uid)
{
    assert(id_node != NULL && id_node->kind == AST_ID);
    assert(id_node->id.name != NULL);

    int needed = snprintf(NULL, 0, "%s$%zu", id_node->id.name, uid);
    if (needed < 0)
    {
        return ERR_INTERNAL;
    }

    char *new_name = malloc((size_t)needed + 1);
    if (new_name == NULL)
    {
        return ERR_INTERNAL;
    }

    snprintf(new_name, (size_t)needed + 1, "%s$%zu", id_node->id.name, uid);
    free(id_node->id.name);
    id_node->id.name = new_name;
    return ERR_OK;
}

/**
 * @brief Sestaví pole parametrů funkce ze všech jejích seznamů parametrů.
 *
 * @param func_node Uzel druhu AST_FUNC_DEF (nesmí být NULL).
 * @param out_params Výstupní pole parametrů (nesmí být NULL).
 * @param out_count Výstupní počet parametrů (nesmí být NULL).
 * @param out_list_sizes Výstupní velikosti seznamů, NULL bez seznamů (nesmí být NULL).
 * @param out_list_count Výstupní počet seznamů (nesmí být NULL).
 * @return ERR_OK při úspěchu, ERR_SEMANTIC_UNDEFINED při neznámém typu,
 * ERR_SEMANTIC_REDEFINE při duplicitním jménu, ERR_INTERNAL při selhání
 * alokace nebo uzlu jiného druhu než AST_PARAM.
 */
static int sem_build_params(ast_node_t *func_node, param_t **out_params, size_t *out_count,
                            size_t **out_list_sizes, size_t *out_list_count)
{
    assert(func_node != NULL && func_node->kind == AST_FUNC_DEF);
    assert(out_params != NULL && out_count != NULL);
    assert(out_list_sizes != NULL && out_list_count != NULL);

    *out_params = NULL;
    *out_count = 0;
    *out_list_sizes = NULL;
    *out_list_count = 0;

    ast_node_array_t *lists = &func_node->func_def.params_array;
    size_t list_count = lists->node_count;
    if (list_count == 0)
    {
        return ERR_OK;
    }

    size_t *list_sizes = malloc(list_count * sizeof(size_t));
    if (list_sizes == NULL)
    {
        return ERR_INTERNAL;
    }

    size_t count = 0;
    for (size_t l = 0; l < list_count; l++)
    {
        ast_node_t *list = lists->data_items[l];
        if (list == NULL || list->kind != AST_ARGS_PARAMS_ARRAY)
        {
            free(list_sizes);
            return ERR_INTERNAL;
        }
        list_sizes[l] = list->params_args_array.list_array.node_count;
        count += list_sizes[l];
    }

    param_t *params = NULL;
    if (count > 0)
    {
        params = calloc(count, sizeof(param_t));
        if (params == NULL)
        {
            free(list_sizes);
            return ERR_INTERNAL;
        }
    }

    int rc = ERR_OK;
    size_t k = 0; /* průběžný index parametru přes všechny seznamy */
    for (size_t l = 0; l < list_count && rc == ERR_OK; l++)
    {
        ast_node_array_t *list = &lists->data_items[l]->params_args_array.list_array;
        for (size_t i = 0; i < list->node_count && rc == ERR_OK; i++, k++)
        {
            ast_node_t *param = list->data_items[i];
            if (param == NULL || param->kind != AST_PARAM)
            {
                rc = ERR_INTERNAL;
                break;
            }

            const char *name = param->param.variable_name->id.name;
            params[k].type = ast_node_to_type(param->param.declared_type);
            if (params[k].type == TYPE_UNKNOWN)
            {
                rc = ERR_SEMANTIC_UNDEFINED;
                break;
            }

            for (size_t j = 0; j < k; j++)
            {
                if (strcmp(params[j].name, name) == 0)
                {
                    rc = ERR_SEMANTIC_REDEFINE;
                    break;
                }
            }
            if (rc != ERR_OK)
            {
                break;
            }

            size_t len = strlen(name) + 1;
            params[k].name = malloc(len);
            if (params[k].name == NULL)
            {
                rc = ERR_INTERNAL;
                break;
            }
            memcpy(params[k].name, name, len);
        }
    }

    if (rc != ERR_OK)
    {
        for (size_t i = 0; i < count; i++)
        {
            free(params[i].name);
        }
        free(params);
        free(list_sizes);
        return rc;
    }

    *out_params = params;
    *out_count = count;
    *out_list_sizes = list_sizes;
    *out_list_count = list_count;
    return ERR_OK;
}

/**
 * @brief Zaregistruje hlavičku uživatelské funkce do tabulky funkcí.
 *
 * @param ctx Kontext analýzy (nesmí být NULL).
 * @param func_node Uzel druhu AST_FUNC_DEF (nesmí být NULL).
 * @return ERR_OK při úspěchu, ERR_SEMANTIC_REDEFINE při redefinici funkce
 * nebo duplicitním jménu parametru, ERR_SEMANTIC_UNDEFINED při neznámém typu
 * parametru nebo návratového typu, ERR_INTERNAL při selhání alokace.
 */
static int sem_register_func_header(sem_ctx_t *ctx, ast_node_t *func_node)
{
    assert(ctx != NULL);
    assert(func_node != NULL && func_node->kind == AST_FUNC_DEF);

    symbol_t *sym = NULL;
    symtable_result_t res =
        scope_declare_function(ctx->scopes, func_node->func_def.func_name->id.name, &sym);
    if (res == SYMTABLE_ERR_ALREADY_EXISTS)
    {
        return ERR_SEMANTIC_REDEFINE;
    }
    if (res != SYMTABLE_OK)
    {
        return ERR_INTERNAL;
    }

    if (func_node->func_def.return_type != NULL)
    {
        type_t type = ast_node_to_type(func_node->func_def.return_type);
        if (type == TYPE_UNKNOWN)
        {
            return ERR_SEMANTIC_UNDEFINED;
        }
        sym->data.func.return_type = type;
    }

    param_t *params = NULL;
    size_t count = 0;
    size_t *list_sizes = NULL;
    size_t list_count = 0;
    int rc = sem_build_params(func_node, &params, &count, &list_sizes, &list_count);
    if (rc != ERR_OK)
    {
        return rc;
    }

    sym->data.func.params = params;
    sym->data.func.param_count = count;
    sym->data.func.list_sizes = list_sizes;
    sym->data.func.list_count = list_count;
    return ERR_OK;
}

/**
 * @brief Ověří, že program obsahuje právě jednu správnou funkci s @main.
 *
 * @param program Uzel druhu AST_PROGRAM (nesmí být NULL).
 * @return ERR_OK při úspěchu, ERR_SEMANTIC_UNDEFINED při chybějící @main,
 * ERR_SEMANTIC_REDEFINE při více @main, ERR_SEMANTIC_ARGUMENTS při parametrech
 * @main, ERR_SEMANTIC_TYPE při jiném návratovém typu než Unit.
 */
static int sem_check_main(const ast_node_t *program)
{
    assert(program != NULL && program->kind == AST_PROGRAM);

    const ast_node_t *main_node = NULL;
    size_t main_count = 0;
    for (size_t i = 0; i < program->program.body.node_count; i++)
    {
        const ast_node_t *item = program->program.body.data_items[i];
        if (item == NULL)
        {
            return ERR_INTERNAL;
        }
        if (item->kind == AST_FUNC_DEF && item->func_def.is_main)
        {
            main_node = item;
            main_count++;
        }
    }

    if (main_count == 0)
    {
        return ERR_SEMANTIC_UNDEFINED;
    }
    if (main_count > 1)
    {
        return ERR_SEMANTIC_REDEFINE;
    }

    const ast_node_array_t *plists = &main_node->func_def.params_array;
    for (size_t i = 0; i < plists->node_count; i++)
    {
        const ast_node_t *list = plists->data_items[i];
        if (list == NULL)
        {
            return ERR_INTERNAL;
        }
        if (list->params_args_array.list_array.node_count > 0)
        {
            return ERR_SEMANTIC_ARGUMENTS;
        }
    }

    const ast_node_t *ret = main_node->func_def.return_type;
    if (ret != NULL && ast_node_to_type(ret) != TYPE_UNIT)
    {
        return ERR_SEMANTIC_TYPE;
    }

    return ERR_OK;
}

static bool sem_ends_with_return(const ast_node_t *node)
{
    if (node == NULL)
    {
        return false;
    }

    if (node->kind == AST_BLOCK)
    {
        size_t count = node->block.statements.node_count;
        if (count == 0)
        {
            return false;
        }
        node = node->block.statements.data_items[count - 1];
    }
    switch (node->kind)
    {
    case AST_RETURN:
        return true;
    case AST_IF:
        return sem_ends_with_return(node->if_condition.else_branch) &&
               sem_ends_with_return(node->if_condition.then_branch);
    default:
        return false;
    }
}

static type_t sem_body_result_type(sem_ctx_t *ctx, ast_node_t *body)
{
    ast_node_t *last_statement = body;
    if (body->kind == AST_BLOCK)
    {
        if (body->block.statements.node_count == 0)
        {
            return TYPE_UNIT;
        }

        last_statement = body->block.statements.data_items[body->block.statements.node_count - 1];
    }
    // BOOLTHEN (else if) je AST_IF, necháme projít switchem pro rekurzivní vyhodnocení
    else if (body->kind != AST_IF)
    {
        return ast_node_to_type(body->data_type);
    }

    switch (last_statement->kind)
    {
    case AST_EXPR_STMT:
        return ast_node_to_type(last_statement->expr_stmt.expression->data_type);
    case AST_VAL_DEF:
    case AST_VAR_DEF:
    case AST_ASSIGN:
    case AST_WHILE:
        return TYPE_UNIT;
    case AST_RETURN:
        return ctx->current_func->data.func.return_type;
    case AST_IF:
    {
        type_t then_type = sem_body_result_type(ctx, last_statement->if_condition.then_branch);
        type_t else_type;
        if (last_statement->if_condition.else_branch == NULL)
        {
            else_type = TYPE_UNIT;
        }
        else
        {
            else_type = sem_body_result_type(ctx, last_statement->if_condition.else_branch);
        }
        if (sem_ends_with_return(last_statement))
        {
            return ctx->current_func->data.func.return_type;
        }
        else if (then_type == TYPE_UNIT && else_type == TYPE_UNIT)
        {
            return TYPE_UNIT;
        }
        else
        {
            return TYPE_UNKNOWN;
        }
    }
    case AST_BLOCK:
        return sem_body_result_type(ctx, last_statement);
    default:
        return ast_node_to_type(last_statement->data_type);
    }
}

/* --- Dopředné deklarace průchodových funkcí --- */

static int sem_visit_stmt(sem_ctx_t *ctx, ast_node_t *node);
static int sem_visit_block(sem_ctx_t *ctx, ast_node_t *block_node);
static int sem_visit_expr(sem_ctx_t *ctx, ast_node_t **node_ptr);
static int sem_visit_call(sem_ctx_t *ctx, ast_node_t *call_node);
static int sem_register_builtins(sem_ctx_t *ctx);
static int sem_visit_func_def(sem_ctx_t *ctx, ast_node_t *func_node);
static int sem_analyze_func(sem_ctx_t *ctx, size_t index);

/* --- Průchod výrazů --- */

static int sem_visit_expr(sem_ctx_t *ctx, ast_node_t **node_ptr)
{
    assert(ctx != NULL);
    if (node_ptr == NULL || *node_ptr == NULL)
    {
        return ERR_OK;
    }

    ast_node_t *node = *node_ptr;
    int rc = ERR_OK;

    switch (node->kind)
    {
    case AST_INT_LIT:
        node->data_type = &ast_type_int;
        break;

    case AST_DOUBLE_LIT:
        node->data_type = &ast_type_double;
        break;

    case AST_STR_LIT:
        node->data_type = &ast_type_string;
        break;

    case AST_BOOL_LIT:
        node->data_type = &ast_type_boolean;
        break;

    case AST_UNIT_LIT:
        node->data_type = &ast_type_unit;
        break;

    case AST_ID:
    {
        symbol_t *sym = scope_lookup(ctx->scopes, node->id.name);
        if (sym == NULL)
        {
            return ERR_SEMANTIC_UNDEFINED;
        }

        if (sym->kind == SYMBOL_FUNC)
        {
            ast_node_t *call = ast_node_create(node->row, AST_CALL);
            if (call == NULL)
            {
                return ERR_INTERNAL;
            }
            call->call.called_expression = node;
            *node_ptr = call;
            return sem_visit_call(ctx, call);
        }

        node->data_type = type_to_ast_node(sym->data.var.type);

        rc = sem_rename_id_with_uid(node, sym->data.var.uid);
        if (rc != ERR_OK)
        {
            return rc;
        }

        break;
    }

    case AST_UNOP:
        rc = sem_visit_expr(ctx, &node->unop.operand);
        if (rc != ERR_OK)
        {
            return rc;
        }

        ast_node_t *op_type = node->unop.operand->data_type;
        ast_unop_t unop = node->unop.unop_kind;

        if (unop == AST_UOP_PLUS || unop == AST_UOP_NEG)
        {
            if (op_type == &ast_type_int || op_type == &ast_type_double)
            {
                node->data_type = op_type;
            }
            else
            {
                return ERR_SEMANTIC_TYPE;
            }
        }
        else if (unop == AST_UOP_NOT)
        {
            if (op_type == &ast_type_boolean)
            {
                node->data_type = &ast_type_boolean;
            }
            else
            {
                return ERR_SEMANTIC_TYPE;
            }
        }

        break;

    case AST_BINOP:
        rc = sem_visit_expr(ctx, &node->binop.left_operand);
        if (rc != ERR_OK)
        {
            return rc;
        }
        rc = sem_visit_expr(ctx, &node->binop.right_operand);
        if (rc != ERR_OK)
        {
            return rc;
        }

        ast_node_t *left_op_type = node->binop.left_operand->data_type;
        ast_node_t *right_op_type = node->binop.right_operand->data_type;
        ast_binop_t binop = node->binop.binop_operator;

        if (binop == AST_OP_SUB || binop == AST_OP_MUL || binop == AST_OP_DIV ||
            binop == AST_OP_ADD)
        {
            if (left_op_type == &ast_type_string && right_op_type == &ast_type_string &&
                binop == AST_OP_ADD)
            {
                node->data_type = &ast_type_string;
            }
            else if ((left_op_type == &ast_type_int || left_op_type == &ast_type_double) &&
                     (right_op_type == &ast_type_int || right_op_type == &ast_type_double))
            {

                if (left_op_type == &ast_type_double || right_op_type == &ast_type_double)
                {
                    node->data_type = &ast_type_double;
                }
                else
                {
                    node->data_type = &ast_type_int;
                }
            }
            else
            {
                return ERR_SEMANTIC_TYPE;
            }
        }
        else if (binop == AST_OP_LT || binop == AST_OP_LE || binop == AST_OP_GT ||
                 binop == AST_OP_GE || binop == AST_OP_EQ || binop == AST_OP_NEQ)
        {
            if ((left_op_type == &ast_type_int || left_op_type == &ast_type_double) &&
                (right_op_type == &ast_type_int || right_op_type == &ast_type_double))
            {
                node->data_type = &ast_type_boolean;
            }
            else if (left_op_type == &ast_type_string && right_op_type == &ast_type_string)
            {
                node->data_type = &ast_type_boolean;
            }
            else if ((binop == AST_OP_EQ || binop == AST_OP_NEQ) &&
                     left_op_type == &ast_type_boolean && right_op_type == &ast_type_boolean)
            {
                node->data_type = &ast_type_boolean;
            }
            else
            {
                return ERR_SEMANTIC_TYPE;
            }
        }
        else if (binop == AST_OP_AND || binop == AST_OP_OR)
        {
            if (left_op_type == &ast_type_boolean && right_op_type == &ast_type_boolean)
            {
                node->data_type = &ast_type_boolean;
            }
            else
            {
                return ERR_SEMANTIC_TYPE;
            }
        }

        break;

    case AST_CALL:
        rc = sem_visit_call(ctx, node);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;

    default:
        return ERR_INTERNAL;
    }
    return ERR_OK;
}

static int sem_visit_call(sem_ctx_t *ctx, ast_node_t *call_node)
{
    assert(call_node != NULL && call_node->kind == AST_CALL);
    int rc = ERR_OK;

    for (size_t i = 0; i < call_node->call.args_array.node_count; i++)
    {
        ast_node_t *args_list = call_node->call.args_array.data_items[i];
        if (args_list == NULL || args_list->kind != AST_ARGS_PARAMS_ARRAY)
        {
            return ERR_INTERNAL;
        }

        ast_node_array_t *items = &args_list->params_args_array.list_array;
        for (size_t j = 0; j < items->node_count; j++)
        {
            rc = sem_visit_expr(ctx, &items->data_items[j]);
            if (rc != ERR_OK)
            {
                return rc;
            }
        }
    }

    symbol_t *sym = scope_lookup_function(ctx->scopes, call_node->call.called_expression->id.name);
    if (sym == NULL)
    {
        return ERR_SEMANTIC_UNDEFINED;
    }

    if (call_node->call.args_array.node_count != sym->data.func.list_count)
    {
        return ERR_SEMANTIC_ARGUMENTS;
    }

    size_t param_idx = 0;
    for (size_t l = 0; l < sym->data.func.list_count; l++)
    {
        ast_node_t *args_list = call_node->call.args_array.data_items[l];
        ast_node_array_t *items = &args_list->params_args_array.list_array;

        if (items->node_count != sym->data.func.list_sizes[l])
        {
            return ERR_SEMANTIC_ARGUMENTS;
        }

        if (strcmp(sym->name, "print") == 0 || strcmp(sym->name, "toStr") == 0)
        {
            ast_node_t *arg_type = items->data_items[0]->data_type;
            if (arg_type == NULL)
            {
                return ERR_SEMANTIC_ARGUMENTS;
            }
            call_node->data_type = type_to_ast_node(sym->data.func.return_type);
            return ERR_OK;
        }

        for (size_t i = 0; i < items->node_count; i++)
        {
            ast_node_t *arg_node = items->data_items[i];
            ast_node_t *expected_type = type_to_ast_node(sym->data.func.params[param_idx++].type);

            if (arg_node->data_type != expected_type)
            {
                if (!(expected_type == &ast_type_double && arg_node->data_type == &ast_type_int))
                {
                    return ERR_SEMANTIC_ARGUMENTS;
                }
            }
        }
    }

    call_node->data_type = type_to_ast_node(sym->data.func.return_type);
    return ERR_OK;
}

/* --- Průchod bloků a příkazů --- */

static int sem_visit_block(sem_ctx_t *ctx, ast_node_t *block_node)
{
    assert(block_node != NULL && block_node->kind == AST_BLOCK);

    if (!scope_push(ctx->scopes))
    {
        return ERR_INTERNAL;
    }

    int rc = ERR_OK;
    ast_node_array_t *stmts = &block_node->block.statements;
    for (size_t i = 0; i < stmts->node_count; i++)
    {
        rc = sem_visit_stmt(ctx, stmts->data_items[i]);
        if (rc != ERR_OK)
        {
            break;
        }
    }

    scope_pop(ctx->scopes);
    return rc;
}

static int sem_visit_stmt(sem_ctx_t *ctx, ast_node_t *node)
{
    if (node == NULL)
    {
        return ERR_OK;
    }

    int rc = ERR_OK;

    switch (node->kind)
    {
    case AST_BLOCK:
        return sem_visit_block(ctx, node);

    case AST_VAL_DEF:
    case AST_VAR_DEF:
    {
        symtable_result_t sym_result;
        symbol_t *sym = NULL;
        type_t final_type;
        const char *name = node->shared_def.variable_name->id.name;
        rc = sem_visit_expr(ctx, &node->shared_def.value);
        if (rc != ERR_OK)
        {
            return rc;
        }

        type_t real_type = ast_node_to_type(node->shared_def.value->data_type);
        if (real_type == TYPE_UNKNOWN)
        {
            return ERR_SEMANTIC_TYPE;
        }

        if (node->shared_def.declared_type != NULL)
        {
            type_t declared_type = ast_node_to_type(node->shared_def.declared_type);
            if (declared_type == TYPE_UNKNOWN)
            {
                return ERR_SEMANTIC_UNDEFINED;
            }
            if (real_type == declared_type ||
                (real_type == TYPE_INT && declared_type == TYPE_DOUBLE))
            {
                final_type = declared_type;
            }
            else
            {
                return ERR_SEMANTIC_TYPE;
            }
        }
        else
        {
            final_type = real_type;
        }

        sym_result = scope_declare(ctx->scopes, name, &sym);
        if (sym_result == SYMTABLE_ERR_ALREADY_EXISTS)
        {
            return ERR_SEMANTIC_REDEFINE;
        }
        else if (sym_result == SYMTABLE_ERR_ALLOC)
        {
            return ERR_INTERNAL;
        }

        rc = sem_rename_id_with_uid(node->shared_def.variable_name, sym->data.var.uid);
        if (rc != ERR_OK)
        {
            return rc;
        }

        sym->data.var.is_mutable = node->kind == AST_VAR_DEF;
        sym->data.var.type = final_type;
        node->shared_def.variable_name->data_type = type_to_ast_node(final_type);

        return ERR_OK;
    }
    case AST_ASSIGN:
    {
        symbol_t *sym = NULL;
        rc = sem_visit_expr(ctx, &node->assign.value);
        if (rc != ERR_OK)
        {
            return rc;
        }
        type_t real_type = ast_node_to_type(node->assign.value->data_type);
        if (real_type == TYPE_UNKNOWN)
        {
            return ERR_SEMANTIC_TYPE;
        }

        sym = scope_lookup(ctx->scopes, node->assign.target->id.name);
        if (sym == NULL)
        {
            return ERR_SEMANTIC_UNDEFINED;
        }
        else if (sym->kind == SYMBOL_FUNC)
        {
            return ERR_SEMANTIC_READONLY;
        }
        else if (!sym->data.var.is_mutable)
        {
            return ERR_SEMANTIC_READONLY;
        }

        type_t var_type = sym->data.var.type;
        if (real_type != var_type && !(real_type == TYPE_INT && var_type == TYPE_DOUBLE))
        {
            return ERR_SEMANTIC_TYPE;
        }

        rc = sem_rename_id_with_uid(node->assign.target, sym->data.var.uid);
        if (rc != ERR_OK)
        {
            return rc;
        }

        node->assign.target->data_type = type_to_ast_node(sym->data.var.type);
        return ERR_OK;
    }

    case AST_RETURN:
    {
        if (node->ret_node.value != NULL)
        {
            rc = sem_visit_expr(ctx, &node->ret_node.value);
            if (rc != ERR_OK)
            {
                return rc;
            }
        }

        type_t ret_type = ctx->current_func->data.func.return_type;
        if (ret_type == TYPE_UNKNOWN)
        {
            return ERR_SEMANTIC_TYPE;
        }

        if (node->ret_node.value == NULL && ret_type != TYPE_UNIT)
        {
            return ERR_SEMANTIC_TYPE;
        }

        if (ret_type == TYPE_UNIT)
        {
            return ERR_OK;
        }

        type_t value_type = ast_node_to_type(node->ret_node.value->data_type);
        if (value_type != ret_type && !(ret_type == TYPE_DOUBLE && value_type == TYPE_INT))
        {
            return ERR_SEMANTIC_TYPE;
        }
        return ERR_OK;
    }

    case AST_IF:
        rc = sem_visit_expr(ctx, &node->if_condition.condition);
        if (rc != ERR_OK)
        {
            return rc;
        }

        if (node->if_condition.condition->data_type != &ast_type_boolean)
        {
            return ERR_SEMANTIC_TYPE;
        }

        rc = sem_visit_stmt(ctx, node->if_condition.then_branch);
        if (rc != ERR_OK)
        {
            return rc;
        }
        if (node->if_condition.else_branch != NULL)
        {
            rc = sem_visit_stmt(ctx, node->if_condition.else_branch);
            if (rc != ERR_OK)
            {
                return rc;
            }
        }
        return ERR_OK;

    case AST_WHILE:
        rc = sem_visit_expr(ctx, &node->while_loop.condition);
        if (rc != ERR_OK)
        {
            return rc;
        }

        if (node->while_loop.condition->data_type != &ast_type_boolean)
        {
            return ERR_SEMANTIC_TYPE;
        }
        return sem_visit_stmt(ctx, node->while_loop.body);

    case AST_EXPR_STMT:
        return sem_visit_expr(ctx, &node->expr_stmt.expression);

    default:
        return sem_visit_expr(ctx, &node);
    }
}

static int register_builtin(scope_stack_t *scopes, const char *name, type_t ret_type,
                            size_t param_count, const type_t *param_types)
{
    symbol_t *sym = NULL;
    symtable_result_t res = scope_declare_function(scopes, name, &sym);
    if (res != SYMTABLE_OK)
    {
        return ERR_INTERNAL;
    }

    sym->data.func.return_type = ret_type;
    sym->data.func.is_defined = true;

    if (param_count > 0)
    {
        sym->data.func.params = calloc(param_count, sizeof(param_t));
        if (sym->data.func.params == NULL)
        {
            return ERR_INTERNAL;
        }
        sym->data.func.param_count = param_count;

        for (size_t i = 0; i < sym->data.func.param_count; i++)
        {
            sym->data.func.params[i].type = param_types[i];

            char *copy = malloc(3);
            if (copy == NULL)
            {
                return ERR_INTERNAL;
            }

            copy[0] = 'p';
            copy[1] = '0' + (char)i;
            copy[2] = '\0';
            sym->data.func.params[i].name = copy;
        }
    }
    else
    {
        sym->data.func.params = NULL;
    }

    sym->data.func.list_sizes = malloc(sizeof(size_t));
    if (sym->data.func.list_sizes == NULL)
    {
        return ERR_INTERNAL;
    }
    sym->data.func.list_sizes[0] = param_count;
    sym->data.func.list_count = 1;

    return ERR_OK;
}

/* --- Hlavní funkce pro registraci všech vestavěných funkcí --- */
static int sem_register_builtins(sem_ctx_t *ctx)
{
    int rc;

    if ((rc = register_builtin(ctx->scopes, "readLine", TYPE_STRING, 0, NULL)) != ERR_OK)
    {
        return rc;
    }

    if ((rc = register_builtin(ctx->scopes, "readInt", TYPE_INT, 0, NULL)) != ERR_OK)
    {
        return rc;
    }

    if ((rc = register_builtin(ctx->scopes, "readDouble", TYPE_DOUBLE, 0, NULL)) != ERR_OK)
    {
        return rc;
    }

    if ((rc = register_builtin(ctx->scopes, "readBoolean", TYPE_BOOL, 0, NULL)) != ERR_OK)
    {
        return rc;
    }

    type_t t_print[] = {TYPE_UNKNOWN};
    if ((rc = register_builtin(ctx->scopes, "print", TYPE_UNIT, 1, t_print)) != ERR_OK)
    {
        return rc;
    }

    type_t t_toInt[] = {TYPE_DOUBLE};
    if ((rc = register_builtin(ctx->scopes, "toInt", TYPE_INT, 1, t_toInt)) != ERR_OK)
    {
        return rc;
    }

    type_t t_toStr[] = {TYPE_UNKNOWN};
    if ((rc = register_builtin(ctx->scopes, "toStr", TYPE_STRING, 1, t_toStr)) != ERR_OK)
    {
        return rc;
    }

    type_t t_strLen[] = {TYPE_STRING};
    if ((rc = register_builtin(ctx->scopes, "strLength", TYPE_INT, 1, t_strLen)) != ERR_OK)
    {
        return rc;
    }

    type_t t_subStr[] = {TYPE_STRING, TYPE_INT, TYPE_INT};
    if ((rc = register_builtin(ctx->scopes, "subStr", TYPE_STRING, 3, t_subStr)) != ERR_OK)
    {
        return rc;
    }

    type_t t_ord[] = {TYPE_STRING, TYPE_INT};
    if ((rc = register_builtin(ctx->scopes, "ord", TYPE_INT, 2, t_ord)) != ERR_OK)
    {
        return rc;
    }

    type_t t_chr[] = {TYPE_INT};
    if ((rc = register_builtin(ctx->scopes, "chr", TYPE_STRING, 1, t_chr)) != ERR_OK)
    {
        return rc;
    }

    return ERR_OK;
}

static int sem_resolve_calls(sem_ctx_t *ctx, ast_node_t *node)
{
    if (node == NULL)
    {
        return ERR_OK;
    }
    int rc = ERR_OK;
    switch (node->kind)
    {
    case AST_BLOCK:
        for (size_t current_node = 0; current_node < node->block.statements.node_count;
             current_node++)
        {
            rc = sem_resolve_calls(ctx, node->block.statements.data_items[current_node]);
            if (rc != ERR_OK)
            {
                return rc;
            }
        }
        break;
    case AST_VAL_DEF:
    case AST_VAR_DEF:
        rc = sem_resolve_calls(ctx, node->shared_def.value);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    case AST_ASSIGN:
        rc = sem_resolve_calls(ctx, node->assign.value);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    case AST_RETURN:
        rc = sem_resolve_calls(ctx, node->ret_node.value);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    case AST_IF:
        rc = sem_resolve_calls(ctx, node->if_condition.condition);
        if (rc != ERR_OK)
        {
            return rc;
        }
        rc = sem_resolve_calls(ctx, node->if_condition.then_branch);
        if (rc != ERR_OK)
        {
            return rc;
        }
        rc = sem_resolve_calls(ctx, node->if_condition.else_branch);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    case AST_WHILE:
        rc = sem_resolve_calls(ctx, node->while_loop.condition);
        if (rc != ERR_OK)
        {
            return rc;
        }
        rc = sem_resolve_calls(ctx, node->while_loop.body);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    case AST_EXPR_STMT:
        rc = sem_resolve_calls(ctx, node->expr_stmt.expression);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    case AST_BINOP:
        rc = sem_resolve_calls(ctx, node->binop.left_operand);
        if (rc != ERR_OK)
        {
            return rc;
        }
        rc = sem_resolve_calls(ctx, node->binop.right_operand);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    case AST_UNOP:
        rc = sem_resolve_calls(ctx, node->unop.operand);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    case AST_ID:
    {
        const char *name = node->id.name;
        size_t count = ctx->program->program.body.node_count;
        size_t j;
        for (j = 0; j < count; j++)
        {
            ast_node_t *item = ctx->program->program.body.data_items[j];
            if (item->kind == AST_FUNC_DEF && item->func_def.params_array.node_count == 0 &&
                strcmp(item->func_def.func_name->id.name, name) == 0)
            {
                break;
            }
        }

        if (j == count)
        {
            break;
        }
        ast_node_t *called_func = ctx->program->program.body.data_items[j];
        if (called_func->func_def.return_type != NULL)
        {
            break;
        }

        if (ctx->func_states[j] == FUNC_IN_PROGRESS)
        {
            return ERR_SEMANTIC_TYPE;
        }
        rc = sem_analyze_func(ctx, j);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    }
    case AST_CALL:
    {
        const char *name = node->call.called_expression->id.name;
        size_t count = ctx->program->program.body.node_count;
        size_t j;
        for (j = 0; j < count; j++)
        {
            ast_node_t *item = ctx->program->program.body.data_items[j];
            if (item->kind == AST_FUNC_DEF)
            {
                if (strcmp(item->func_def.func_name->id.name, name) == 0)
                {
                    break;
                }
            }
        }

        // FUNEXP, prochází argumenty
        for (size_t i = 0; i < node->call.args_array.node_count; i++)
        {
            ast_node_t *args_list = node->call.args_array.data_items[i];
            if (args_list == NULL || args_list->kind != AST_ARGS_PARAMS_ARRAY)
            {
                return ERR_INTERNAL;
            }

            ast_node_array_t *items = &args_list->params_args_array.list_array;
            for (size_t k = 0; k < items->node_count; k++)
            {
                rc = sem_resolve_calls(ctx, items->data_items[k]);
                if (rc != ERR_OK)
                {
                    return rc;
                }
            }
        }

        if (j == count)
        {
            break;
        }
        ast_node_t *called_func = ctx->program->program.body.data_items[j];
        if (called_func->func_def.return_type != NULL)
        {
            break;
        }

        if (ctx->func_states[j] == FUNC_IN_PROGRESS)
        {
            return ERR_SEMANTIC_TYPE;
        }
        rc = sem_analyze_func(ctx, j);
        if (rc != ERR_OK)
        {
            return rc;
        }
        break;
    }
    default:
        break;
    }
    return rc;
}

/* --- Průchod definice funkce --- */
static int sem_analyze_func(sem_ctx_t *ctx, size_t index)
{
    int rc;
    ast_node_t *func = ctx->program->program.body.data_items[index];
    if (func->kind != AST_FUNC_DEF)
    {
        return ERR_OK;
    }

    if (ctx->func_states[index] == FUNC_DONE)
    {
        return ERR_OK;
    }

    ctx->func_states[index] = FUNC_IN_PROGRESS;
    rc = sem_resolve_calls(ctx, func->func_def.body);
    if (rc != ERR_OK)
    {
        return rc;
    }
    rc = sem_visit_func_def(ctx, func);
    if (rc != ERR_OK)
    {
        return rc;
    }

    ctx->func_states[index] = FUNC_DONE;

    return rc;
}

static int sem_visit_func_def(sem_ctx_t *ctx, ast_node_t *func_node)
{
    assert(func_node != NULL && func_node->kind == AST_FUNC_DEF);

    ctx->current_func = scope_lookup_function(ctx->scopes, func_node->func_def.func_name->id.name);
    if (ctx->current_func == NULL)
    {
        return ERR_INTERNAL;
    }

    if (!scope_push(ctx->scopes))
    {
        return ERR_INTERNAL;
    }

    int rc = ERR_OK;
    symtable_result_t sym_result;
    symbol_t *sym = NULL;

    ast_node_array_t *lists = &func_node->func_def.params_array;
    for (size_t l = 0; l < lists->node_count && rc == ERR_OK; l++)
    {
        ast_node_t *plist = lists->data_items[l];
        if (plist == NULL || plist->kind != AST_ARGS_PARAMS_ARRAY)
        {
            rc = ERR_INTERNAL;
            break;
        }
        ast_node_array_t *list = &plist->params_args_array.list_array;

        for (size_t i = 0; i < list->node_count && rc == ERR_OK; i++)
        {
            ast_node_t *param = list->data_items[i];
            if (param == NULL || param->kind != AST_PARAM)
            {
                rc = ERR_INTERNAL;
                break;
            }

            const char *name = param->param.variable_name->id.name;

            type_t declared_type = ast_node_to_type(param->param.declared_type);
            if (declared_type == TYPE_UNKNOWN)
            {
                rc = ERR_SEMANTIC_UNDEFINED;
                break;
            }

            sym_result = scope_declare(ctx->scopes, name, &sym);
            if (sym_result == SYMTABLE_ERR_ALREADY_EXISTS)
            {
                rc = ERR_SEMANTIC_REDEFINE;
                break;
            }
            else if (sym_result == SYMTABLE_ERR_ALLOC)
            {
                rc = ERR_INTERNAL;
                break;
            }
            sym->data.var.type = declared_type;
            sym->data.var.is_mutable = false;
            rc = sem_rename_id_with_uid(param->param.variable_name, sym->data.var.uid);
        }
    }

    if (func_node->func_def.body != NULL && rc == ERR_OK)
    {
        if (func_node->func_def.body->kind == AST_BLOCK)
        {
            rc = sem_visit_block(ctx, func_node->func_def.body);
        }
        else
        {
            rc = sem_visit_expr(ctx, &func_node->func_def.body);
        }
    }

    if (rc == ERR_OK)
    {
        type_t last_statement_type = sem_body_result_type(ctx, func_node->func_def.body);
        type_t func_type = ast_node_to_type(func_node->func_def.return_type);
        switch (func_type)
        {
        case TYPE_UNIT:
            break;
        case TYPE_UNKNOWN:
            if (last_statement_type == TYPE_UNKNOWN)
            {
                rc = ERR_SEMANTIC_TYPE;
            }
            else if (last_statement_type != TYPE_UNIT && func_node->func_def.is_main)
            {
                rc = ERR_SEMANTIC_TYPE;
            }
            else
            {
                ctx->current_func->data.func.return_type = last_statement_type;
            }
            break;
        default:
            if (last_statement_type != func_type &&
                !(last_statement_type == TYPE_INT && func_type == TYPE_DOUBLE))
            {
                rc = ERR_SEMANTIC_TYPE;
            }
            break;
        }
    }
    ctx->current_func = NULL;
    scope_pop(ctx->scopes);
    return rc;
}

int semantic_run(ast_node_t *program)
{
    if (program == NULL || program->kind != AST_PROGRAM)
    {
        return ERR_INTERNAL;
    }

    sem_ctx_t ctx;
    ctx.current_func = NULL;
    ctx.scopes = scope_init();
    if (ctx.scopes == NULL)
    {
        return ERR_INTERNAL;
    }

    int rc = ERR_OK;

    ctx.func_states = calloc(program->program.body.node_count, sizeof(func_state_t));
    if (ctx.func_states == NULL && program->program.body.node_count)
    {
        rc = ERR_INTERNAL;
        goto cleanup;
    }
    ctx.program = program;

    /* 1. PRŮCHOD: Registrace vestavěných funkcí a hlaviček uživatelských funkcí */

    rc = sem_register_builtins(&ctx);
    if (rc != ERR_OK)
    {
        goto cleanup;
    }

    for (size_t i = 0; i < program->program.body.node_count; i++)
    {
        ast_node_t *item = program->program.body.data_items[i];
        if (item == NULL)
        {
            rc = ERR_INTERNAL;
            goto cleanup;
        }

        if (item->kind == AST_FUNC_DEF)
        {
            rc = sem_register_func_header(&ctx, item);
            if (rc != ERR_OK)
            {
                goto cleanup;
            }
        }
    }
    rc = sem_check_main(program);
    if (rc != ERR_OK)
    {
        goto cleanup;
    }

    /* 2. PRŮCHOD: Analýza těl funkcí */
    for (size_t i = 0; i < program->program.body.node_count; i++)
    {
        rc = sem_analyze_func(&ctx, i);
        if (rc != ERR_OK)
        {
            goto cleanup;
        }
    }

cleanup:
    free(ctx.func_states);
    scope_free(ctx.scopes);
    return rc;
}