/**
 * @file test_parser_params.c
 * @brief Jednotkové testy pro parse_params (parser_lists.c)
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 */

#include "ast.h"
#include "scanner.h"
#include "parser_internal.h"
#include "errors.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
Překlad a spuštění:
gcc -std=c11 -Wall -Wextra -g -Isrc tests/test_parser_params.c src/parser_lists.c src/parser_types.c
src/token_buffer.c src/scanner.c src/ast.c -o tests/test_parser_params ./tests/test_parser_params

Valgrind:
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1
./tests/test_parser_params
*/

static int checks_total = 0;
static int checks_failed = 0;

#define CHECK(cond, msg)                                                                           \
    do                                                                                             \
    {                                                                                              \
        checks_total++;                                                                            \
        if (!(cond))                                                                               \
        {                                                                                          \
            checks_failed++;                                                                       \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg));                      \
        }                                                                                          \
    } while (0)

static FILE *setup_input(const char *text)
{
    FILE *f = tmpfile();
    if (f)
    {
        fputs(text, f);
        rewind(f);
    }
    return f;
}

/* 1. Prázdný seznam parametrů: () */
static void test_empty_params(void)
{
    FILE *f = setup_input("()");
    parser_t p;
    tok_buffer_init(&p.tb, f);

    ast_node_t *params = NULL;
    int rc = parse_params(&p, &params);

    CHECK(rc == ERR_OK, "(): vraci ERR_OK");
    CHECK(params != NULL && params->kind == AST_ARGS_PARAMS_ARRAY,
          "(): vytvoren uzel AST_ARGS_PARAMS_ARRAY");
    if (params)
    {
        CHECK(params->params_args_array.list_array.node_count == 0, "(): seznam ma 0 prvku");
    }

    ast_node_free(params);
    tok_buffer_destroy(&p.tb);
    fclose(f);
}

/* 2. Jeden a více parametrů: (n: Int) a (a: String, b: Double, c: Unit) */
static void test_multiple_params(void)
{
    FILE *f = setup_input("(n: Int) (a: String, b: Double, c: Unit)");
    parser_t p;
    tok_buffer_init(&p.tb, f);
    ast_node_t *params = NULL;

    /* První seznam: (n: Int) */
    int rc = parse_params(&p, &params);
    CHECK(rc == ERR_OK, "(n: Int): vraci ERR_OK");
    CHECK(params != NULL && params->params_args_array.list_array.node_count == 1,
          "(n: Int): ma 1 parametr");
    if (params && params->params_args_array.list_array.node_count == 1)
    {
        ast_node_t *p0 = params->params_args_array.list_array.data_items[0];
        CHECK(p0->kind == AST_PARAM, "p0 je AST_PARAM");
        CHECK(strcmp(p0->param.variable_name->id.name, "n") == 0, "p0 jmeno je 'n'");
        CHECK(p0->param.declared_type->type_named.builtin == AST_BUILTIN_INT, "p0 typ je Int");
    }
    ast_node_free(params);

    /* Druhý seznam: (a: String, b: Double, c: Unit) */
    params = NULL;
    rc = parse_params(&p, &params);
    CHECK(rc == ERR_OK, "3 parametry: vraci ERR_OK");
    CHECK(params != NULL && params->params_args_array.list_array.node_count == 3,
          "3 parametry: node_count == 3");
    if (params && params->params_args_array.list_array.node_count == 3)
    {
        ast_node_t **items = params->params_args_array.list_array.data_items;
        CHECK(strcmp(items[0]->param.variable_name->id.name, "a") == 0 &&
                  items[0]->param.declared_type->type_named.builtin == AST_BUILTIN_STRING,
              "1. parametr je a: String");
        CHECK(strcmp(items[1]->param.variable_name->id.name, "b") == 0 &&
                  items[1]->param.declared_type->type_named.builtin == AST_BUILTIN_DOUBLE,
              "2. parametr je b: Double");
        CHECK(strcmp(items[2]->param.variable_name->id.name, "c") == 0 &&
                  items[2]->param.declared_type->type_named.builtin == AST_BUILTIN_UNIT,
              "3. parametr je c: Unit");
    }
    ast_node_free(params);

    tok_buffer_destroy(&p.tb);
    fclose(f);
}

/* 3. Koncová čárka (trailing comma): povolená s '\n' před ')', zakázaná bez '\n' */
static void test_trailing_comma(void)
{
    /* Validní koncová čárka (odřádkování před ')') */
    FILE *f1 = setup_input("(x: Int, y: Double,\n)");
    parser_t p1;
    tok_buffer_init(&p1.tb, f1);

    ast_node_t *params = NULL;
    int rc = parse_params(&p1, &params);
    CHECK(rc == ERR_OK, "Trailing comma s \\n: vraci ERR_OK");
    CHECK(params != NULL && params->params_args_array.list_array.node_count == 2,
          "Trailing comma s \\n: nacteny 2 parametry");
    ast_node_free(params);
    tok_buffer_destroy(&p1.tb);
    fclose(f1);

    /* Neplatná koncová čárka (bez odřádkování před ')') */
    FILE *f2 = setup_input("(x: Int, )");
    parser_t p2;
    tok_buffer_init(&p2.tb, f2);

    params = NULL;
    rc = parse_params(&p2, &params);
    CHECK(rc == ERR_SYNTAX, "Trailing comma bez \\n: vraci ERR_SYNTAX");
    CHECK(params == NULL, "Trailing comma bez \\n: out_params je NULL (bez leaku)");
    tok_buffer_destroy(&p2.tb);
    fclose(f2);
}

/* 4. Syntaktické chyby uvnitř seznamu (kontrola úklidu paměti při chybě) */
static void test_syntax_errors_cleanup(void)
{
    const char *bad_inputs[] = {
        "(123: Int)",         /* chybí ID */
        "(a Int)",            /* chybí dvojtečka */
        "(a: Int b: Double)", /* chybí čárka mezi parametry */
        "(a: Int, b: )"       /* chyba až u druhého parametru (musí uvolnit i první!) */
    };

    for (size_t i = 0; i < sizeof(bad_inputs) / sizeof(bad_inputs[0]); i++)
    {
        FILE *f = setup_input(bad_inputs[i]);
        parser_t p;
        tok_buffer_init(&p.tb, f);

        ast_node_t *params = NULL;
        int rc = parse_params(&p, &params);
        CHECK(rc == ERR_SYNTAX, "Chybny vstup vraci ERR_SYNTAX");
        CHECK(params == NULL, "Pri chybe je out_params NULL");

        tok_buffer_destroy(&p.tb);
        fclose(f);
    }
}

/* 5. Parametr typu Boolean (BOOLTHEN, spec 5.2) */
static void test_boolean_param(void)
{
    FILE *f = setup_input("(a: Boolean)");
    parser_t p;
    tok_buffer_init(&p.tb, f);

    ast_node_t *params = NULL;
    int rc = parse_params(&p, &params);
    CHECK(rc == ERR_OK, "(a: Boolean): vraci ERR_OK");
    CHECK(params != NULL && params->params_args_array.list_array.node_count == 1,
          "(a: Boolean): ma 1 parametr");
    if (params && params->params_args_array.list_array.node_count == 1)
    {
        ast_node_t *p0 = params->params_args_array.list_array.data_items[0];
        CHECK(p0->param.declared_type->type_named.builtin == AST_BUILTIN_BOOLEAN,
              "(a: Boolean): typ je Boolean");
    }

    ast_node_free(params);
    tok_buffer_destroy(&p.tb);
    fclose(f);
}

int main(void)
{
    test_empty_params();
    test_multiple_params();
    test_trailing_comma();
    test_syntax_errors_cleanup();
    test_boolean_param();

    printf("Parse params testy: %d/%d kontrol prošlo\n", checks_total - checks_failed,
           checks_total);
    return checks_failed == 0 ? 0 : 1;
}
