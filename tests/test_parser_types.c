/**
 * @file test_parser_types.c
 * @brief Testy pro parsování typů a token buffer
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 */

#include "ast.h"
#include "errors.h"
#include "parser_internal.h"
#include "scanner.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
Překlad a spuštění:
gcc -std=c11 -Wall -Wextra -g -Isrc tests/test_parser_types.c src/parser_types.c
src/token_buffer.c src/scanner.c src/ast.c -o tests/test_parser_types

Valgrind:
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes
./tests/test_parser_types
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

/* Pomocná funkce pro přípravu vstupního souboru v paměti */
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

static void test_parse_valid_types(void)
{
    FILE *f = setup_input("Int Double String Unit Boolean");
    parser_t parser;
    tok_buffer_init(&parser.tb, f);

    ast_node_t *node = NULL;
    int rc;

    /* 1. Int */
    rc = parse_type(&parser, &node);
    CHECK(rc == ERR_OK, "parse_type(Int) vraci ERR_OK");
    CHECK(node != NULL && node->kind == AST_TYPE_NAMED, "Vytvoren uzel AST_TYPE_NAMED");
    CHECK(node != NULL && node->type_named.builtin == AST_BUILTIN_INT, "Rozpoznan AST_BUILTIN_INT");
    ast_node_free(node);

    /* 2. Double */
    rc = parse_type(&parser, &node);
    CHECK(rc == ERR_OK, "parse_type(Double) vraci ERR_OK");
    CHECK(node != NULL && node->type_named.builtin == AST_BUILTIN_DOUBLE,
          "Rozpoznan AST_BUILTIN_DOUBLE");
    ast_node_free(node);

    /* 3. String */
    rc = parse_type(&parser, &node);
    CHECK(rc == ERR_OK, "parse_type(String) vraci ERR_OK");
    CHECK(node != NULL && node->type_named.builtin == AST_BUILTIN_STRING,
          "Rozpoznan AST_BUILTIN_STRING");
    ast_node_free(node);

    /* 4. Unit */
    rc = parse_type(&parser, &node);
    CHECK(rc == ERR_OK, "parse_type(Unit) vraci ERR_OK");
    CHECK(node != NULL && node->type_named.builtin == AST_BUILTIN_UNIT,
          "Rozpoznan AST_BUILTIN_UNIT");
    ast_node_free(node);

    /* 5. Boolean (BOOLTHEN) */
    rc = parse_type(&parser, &node);
    CHECK(rc == ERR_OK, "parse_type(Boolean) vraci ERR_OK");
    CHECK(node != NULL && node->type_named.builtin == AST_BUILTIN_BOOLEAN,
          "Rozpoznan AST_BUILTIN_BOOLEAN");
    ast_node_free(node);

    tok_buffer_destroy(&parser.tb);
    fclose(f);
}

static void test_parse_invalid_types(void)
{
    /* 123 neni typ vubec */
    FILE *f = setup_input("123");
    parser_t parser;
    tok_buffer_init(&parser.tb, f);

    ast_node_t *node = NULL;
    int rc;

    /* 1. 123 -> ocekavame ERR_SYNTAX */
    rc = parse_type(&parser, &node);
    CHECK(rc == ERR_SYNTAX, "parse_type(123) vraci ERR_SYNTAX");

    tok_buffer_destroy(&parser.tb);
    fclose(f);
}

static void test_token_buffer_mechanics(void)
{
    FILE *f = setup_input("val myVar = \"hello\"");
    parser_t parser;
    tok_buffer_init(&parser.tb, f);
    token tok;

    /* Nacteni az na druhy token bez spotrebovani prvniho */
    CHECK(tok_buffer_peek(1, &parser.tb, &tok) == ERR_OK, "Peek na index 1 uspesny");
    CHECK(tok.type == TOK_ID, "Dalsi token je TOK_ID (myVar)");

    /* V bufferu jsou ted min. 2 tokeny. Spotrebujeme prvni (val). */
    tok_buffer_peek(0, &parser.tb, &tok);
    CHECK(tok.type == TOK_KW_VAL, "Aktualni token je TOK_KW_VAL");
    tok_buffer_consume(&parser.tb);

    /* Ted je na cele TOK_ID (myVar). Vyzkousime ukradnuti stringu. */
    tok_buffer_peek(0, &parser.tb, &tok);
    CHECK(tok.type == TOK_ID, "Po consume je na cele TOK_ID");

    char *stolen_str = tok_buffer_take_str(&parser.tb);
    CHECK(stolen_str != NULL && strcmp(stolen_str, "myVar") == 0, "Uspesne ukraden string 'myVar'");

    /* Consume nyni nesmi smazat nas ukradeny string */
    tok_buffer_consume(&parser.tb);

    /* Zbyva '=' a '"hello"'. Nechame je smazat pres destroy, Valgrind hlida
     * leaky. */
    tok_buffer_destroy(&parser.tb);
    fclose(f);

    /* My jsme nyni vlastnici ukradeneho retezce, musime ho uklidit! */
    free(stolen_str);
}

int main(void)
{
    test_parse_valid_types();
    test_parse_invalid_types();
    test_token_buffer_mechanics();

    printf("Parser/Buffer testy: %d/%d kontrol prošlo\n", checks_total - checks_failed,
           checks_total);
    return checks_failed == 0 ? 0 : 1;
}
