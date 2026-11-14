/**
 * @file test_parser_args.c
 * @brief Jednotkové testy pro parse_args s vizuálním výpisem hodnot
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 */

#include "ast.h"
#include "scanner.h"
#include "parser_internal.h"
#include "errors.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
Překlad a spuštění:
gcc -std=c11 -Wall -Wextra -g -Isrc tests/test_parser_args.c src/parser_lists.c src/parser_types.c src/token_buffer.c src/scanner.c src/ast.c -o tests/test_parser_args

Valgrind:
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1 ./tests/test_parser_args
*/

static int checks_total = 0;
static int checks_failed = 0;

#define CHECK(cond, msg)                                                      \
    do                                                                        \
    {                                                                         \
        checks_total++;                                                       \
        if (!(cond))                                                          \
        {                                                                     \
            checks_failed++;                                                  \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
        }                                                                     \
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

/* ------------------------------------------------------------------ */
/* Pomocné funkce pro hezký výpis načtených seznamů argumentů          */
/* ------------------------------------------------------------------ */

static void print_single_arg(const ast_node_t *arg, size_t idx)
{
    if (arg == NULL)
    {
        printf("      [%zu] <NULL>\n", idx);
        return;
    }

    switch (arg->kind)
    {
    case AST_INT_LIT:
        printf("      [%zu] AST_INT_LIT    : %" PRId64 "\n", idx, arg->lit_int.int_num);
        break;
    case AST_DOUBLE_LIT:
        printf("      [%zu] AST_DOUBLE_LIT : %g\n", idx, arg->lit_double.double_num);
        break;
    case AST_STR_LIT:
        printf("      [%zu] AST_STR_LIT    : \"%s\"\n", idx,
               arg->lit_string.string_value ? arg->lit_string.string_value : "<NULL>");
        break;
    case AST_ID:
        printf("      [%zu] AST_ID         : %s\n", idx,
               arg->id.name ? arg->id.name : "<NULL>");
        break;
    default:
        printf("      [%zu] Jiný uzel (kind=%d)\n", idx, (int)arg->kind);
        break;
    }
}

static void print_args_array(const char *label, const ast_node_array_t *args_array)
{
    printf("\n=== TEST: %s ===\n", label);
    printf("  Počet seznamů argumentů v poli (out_args): %zu\n", args_array->node_count);

    for (size_t i = 0; i < args_array->node_count; i++)
    {
        const ast_node_t *list_node = args_array->data_items[i];
        if (list_node == NULL || list_node->kind != AST_ARGS_PARAMS_ARRAY)
        {
            printf("  Seznam #%zu: <NEPLATNÝ UZEL>\n", i);
            continue;
        }

        const ast_node_array_t *inner = &list_node->params_args_array.list_array;
        printf("  Seznam #%zu (řádek %d, počet argumentů: %zu):\n",
               i, list_node->row, inner->node_count);

        if (inner->node_count == 0)
        {
            printf("      (prázdný seznam)\n");
        }
        else
        {
            for (size_t j = 0; j < inner->node_count; j++)
            {
                print_single_arg(inner->data_items[j], j);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Testovací případy                                                  */
/* ------------------------------------------------------------------ */

/* 1. Prázdný seznam argumentů: () */
static void test_empty_args(void)
{
    const char *input = "()";
    FILE *f = setup_input(input);
    scanner sc;
    scanner_init(&sc, f);
    parser_t p;
    tok_buffer_init(&p.tb, &sc);

    ast_node_array_t args_array;
    ast_node_array_init(&args_array);

    int rc = parse_args(&p, &args_array);

    CHECK(rc == ERR_OK, "(): vraci ERR_OK");
    CHECK(args_array.node_count == 1, "(): do out_args pridan 1 uzel seznamu");
    if (args_array.node_count == 1)
    {
        ast_node_t *list_node = args_array.data_items[0];
        CHECK(list_node != NULL && list_node->kind == AST_ARGS_PARAMS_ARRAY,
              "(): uzel je typu AST_ARGS_PARAMS_ARRAY");
        CHECK(list_node->params_args_array.list_array.node_count == 0,
              "(): vnitrni list_array ma 0 prvku");
    }

    print_args_array(input, &args_array);

    ast_node_array_free(&args_array);
    tok_buffer_destroy(&p.tb);
    scanner_destroy(&sc);
    fclose(f);
}

/* 2. Jeden a více argumentů (Int, Double, String, ID) + vícenásobné volání */
static void test_multiple_args(void)
{
    const char *input = "(42) (x, 3.14, \"ahoj\")";
    FILE *f = setup_input(input);
    scanner sc;
    scanner_init(&sc, f);
    parser_t p;
    tok_buffer_init(&p.tb, &sc);

    ast_node_array_t args_array;
    ast_node_array_init(&args_array);

    /* První volání: (42) */
    int rc = parse_args(&p, &args_array);
    CHECK(rc == ERR_OK, "(42): vraci ERR_OK");
    CHECK(args_array.node_count == 1, "(42): args_array ma 1 seznam");
    if (args_array.node_count == 1)
    {
        ast_node_array_t *list0 = &args_array.data_items[0]->params_args_array.list_array;
        CHECK(list0->node_count == 1, "(42): seznam ma 1 argument");
        if (list0->node_count == 1)
        {
            CHECK(list0->data_items[0]->kind == AST_INT_LIT &&
                      list0->data_items[0]->lit_int.int_num == 42,
                  "(42): argument je AST_INT_LIT s hodnotou 42");
        }
    }

    /* Druhé volání do téhož pole: (x, 3.14, "ahoj") */
    rc = parse_args(&p, &args_array);
    CHECK(rc == ERR_OK, "(x, 3.14, \"ahoj\"): vraci ERR_OK");
    CHECK(args_array.node_count == 2, "args_array ma nyni 2 seznamy argumentu");
    if (args_array.node_count == 2)
    {
        ast_node_array_t *list1 = &args_array.data_items[1]->params_args_array.list_array;
        CHECK(list1->node_count == 3, "Druhy seznam ma 3 argumenty");
        if (list1->node_count == 3)
        {
            CHECK(list1->data_items[0]->kind == AST_ID &&
                      strcmp(list1->data_items[0]->id.name, "x") == 0,
                  "1. arg je AST_ID 'x'");
            CHECK(list1->data_items[1]->kind == AST_DOUBLE_LIT &&
                      list1->data_items[1]->lit_double.double_num == 3.14,
                  "2. arg je AST_DOUBLE_LIT 3.14");
            CHECK(list1->data_items[2]->kind == AST_STR_LIT &&
                      strcmp(list1->data_items[2]->lit_string.string_value, "ahoj") == 0,
                  "3. arg je AST_STR_LIT \"ahoj\"");
        }
    }

    print_args_array(input, &args_array);

    ast_node_array_free(&args_array);
    tok_buffer_destroy(&p.tb);
    scanner_destroy(&sc);
    fclose(f);
}

/* 3. Koncová čárka (trailing comma): povolená s '\n' před ')', zakázaná bez '\n' */
static void test_trailing_comma_args(void)
{
    const char *input1 = "(10, \"test\",\n)";
    FILE *f1 = setup_input(input1);
    scanner sc1;
    scanner_init(&sc1, f1);
    parser_t p1;
    tok_buffer_init(&p1.tb, &sc1);

    ast_node_array_t args1;
    ast_node_array_init(&args1);

    int rc = parse_args(&p1, &args1);
    CHECK(rc == ERR_OK, "Trailing comma s \\n: vraci ERR_OK");
    CHECK(args1.node_count == 1 &&
              args1.data_items[0]->params_args_array.list_array.node_count == 2,
          "Trailing comma s \\n: nacteny 2 argumenty");

    print_args_array("(10, \"test\", \\n)", &args1);

    ast_node_array_free(&args1);
    tok_buffer_destroy(&p1.tb);
    scanner_destroy(&sc1);
    fclose(f1);

    /* Neplatná koncová čárka bez odřádkování před ')' */
    FILE *f2 = setup_input("(10, )");
    scanner sc2;
    scanner_init(&sc2, f2);
    parser_t p2;
    tok_buffer_init(&p2.tb, &sc2);

    ast_node_array_t args2;
    ast_node_array_init(&args2);

    rc = parse_args(&p2, &args2);
    CHECK(rc == ERR_SYNTAX, "Trailing comma bez \\n: vraci ERR_SYNTAX");
    CHECK(args2.node_count == 0, "Trailing comma bez \\n: pole args2 zustalo prazdne");

    ast_node_array_free(&args2);
    tok_buffer_destroy(&p2.tb);
    scanner_destroy(&sc2);
    fclose(f2);
}

/* 4. Syntaktické chyby a kontrola úklidu paměti */
static void test_syntax_errors_cleanup(void)
{
    const char *bad_inputs[] = {
        "x, y)",             /* chybí úvodní '(' */
        "(,)",               /* samotná čárka bez výrazu */
        "(a b)",             /* chybí čárka mezi argumenty */
        "(\"alokovany\", )", /* chyba až po alokovaném stringu - musí se uvolnit! */
        "(ident, :)"         /* neplatný token ':' místo druhého výrazu */
    };

    printf("\n=== TEST: Syntaktické chyby ===\n");
    for (size_t i = 0; i < sizeof(bad_inputs) / sizeof(bad_inputs[0]); i++)
    {
        FILE *f = setup_input(bad_inputs[i]);
        scanner sc;
        scanner_init(&sc, f);
        parser_t p;
        tok_buffer_init(&p.tb, &sc);

        ast_node_array_t args;
        ast_node_array_init(&args);

        int rc = parse_args(&p, &args);
        printf("  Vstup %-18s -> návratový kód: %d (očekáváno ERR_SYNTAX=%d)\n",
               bad_inputs[i], rc, ERR_SYNTAX);
        CHECK(rc == ERR_SYNTAX, "Chybny vstup vraci ERR_SYNTAX");
        CHECK(args.node_count == 0, "Pri chybe se nic nepridalo do out_args");

        ast_node_array_free(&args);
        tok_buffer_destroy(&p.tb);
        scanner_destroy(&sc);
        fclose(f);
    }
}

int main(void)
{
    test_empty_args();
    test_multiple_args();
    test_trailing_comma_args();
    test_syntax_errors_cleanup();

    printf("\n----------------------------------------\n");
    printf("Parse args testy: %d/%d kontrol prošlo\n",
           checks_total - checks_failed, checks_total);
    return checks_failed == 0 ? 0 : 1;
}
