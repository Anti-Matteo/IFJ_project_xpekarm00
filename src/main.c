/**
 * @file main.c
 * @brief Implementace mainu
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00]
 */

#include "errors.h"
#include "expr.h"
#include "ast.h"
#include "parser.h"
#include <stdio.h>

int main(int argc, char *argv[])
{
    int rc;
    parser_t *parser = parser_create(stdin);
    if (parser == NULL)
    {
        return ERR_INTERNAL;
    }
    ast_node_t *program = NULL;
    rc = parser_run(parser, &program);
    if (rc != ERR_OK)
    {
        return rc;
    }
    else
    {
        // zavolej sematniku
        // zavolej gen kodu a výsledek dej na
    }
    parser_destroy(parser);
    ast_node_free(program);
    return ERR_OK;
}
