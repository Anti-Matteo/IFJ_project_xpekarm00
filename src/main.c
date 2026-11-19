/**
 * @file main.c
 * @brief Implementace mainu
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00]
 */

#include "errors.h"
#include "ast.h"
#include "parser.h"
#include "semantic.h"
#include "generator.h"
#include <stdio.h>

int main(void)
{
    int rc;
    ast_node_t *program = NULL;
    parser_t *parser = parser_create(stdin);
    if (parser == NULL)
    {
        rc = ERR_INTERNAL;
        goto end;
    }

    rc = parser_run(parser, &program);
    if (rc == ERR_OK)
    {
        rc = semantic_run(program);
        if (rc == ERR_OK)
        {
            rc = generate_code(program);
        }
    }

end:
    parser_destroy(parser);
    ast_node_free(program);
    return rc;
}
