/**
 * @file scanner.c
 * @brief Implementace lexikálního analyzátoru
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#include "scanner.h"
#include <stdlib.h>
#include <stdio.h>

typedef enum
{
    SCAN_START,
} scanner_state;

int get_next_token(scanner *sc, token *tok)
{
    FILE *file = sc->file;

    if (sc->at_line_start)
    {
        sc->at_line_start = false;
        char c = fgetc(file);

        if (c == EOF)
        {
            tok->type = TOK_EOF;
            return EXIT_SUCCESS;
        }
        else if (c != '/' || c != ' ' || c != '\t' || c != '\n' || c != '\r' || c != '\v' || c != '\f')
        {
            // todo add error handling codes
            return EXIT_FAILURE;
        }
        else
        {
            ungetc(c, file);
        }
    }
}

/* AI: Claude (Sonnet 5.5), prompt: "doplň do funkce zbylá klíčová slova ze seznamu" */
bool is_keyword(const char *id, token_type *type)
{
    if (strcmp(id, "if") == 0)
    {
        *type = TOK_KW_IF;
        return true;
    }
    else if (strcmp(id, "else") == 0)
    {
        *type = TOK_KW_ELSE;
        return true;
    }
    else if (strcmp(id, "while") == 0)
    {
        *type = TOK_KW_WHILE;
        return true;
    }
    else if (strcmp(id, "return") == 0)
    {
        *type = TOK_KW_RETURN;
        return true;
    }
    else if (strcmp(id, "def") == 0)
    {
        *type = TOK_KW_DEF;
        return true;
    }
    else if (strcmp(id, "do") == 0)
    {
        *type = TOK_KW_DO;
        return true;
    }
    else if (strcmp(id, "then") == 0)
    {
        *type = TOK_KW_THEN;
        return true;
    }
    else if (strcmp(id, "import") == 0)
    {
        *type = TOK_KW_IMPORT;
        return true;
    }
    else if (strcmp(id, "Int") == 0)
    {
        *type = TOK_KW_INT;
        return true;
    }
    else if (strcmp(id, "Double") == 0)
    {
        *type = TOK_KW_DOUBLE;
        return true;
    }
    else if (strcmp(id, "String") == 0)
    {
        *type = TOK_KW_STRING;
        return true;
    }
    else if (strcmp(id, "Unit") == 0)
    {
        *type = TOK_KW_UNIT;
        return true;
    }
    else if (strcmp(id, "val") == 0)
    {
        *type = TOK_KW_VAL;
        return true;
    }
    else if (strcmp(id, "var") == 0)
    {
        *type = TOK_KW_VAR;
        return true;
    }
    /* Klíčová slova pod čarou (významná v rozšířeních) */
    else if (strcmp(id, "Boolean") == 0)
    {
        *type = TOK_KW_BOOLEAN;
        return true;
    }
    else if (strcmp(id, "case") == 0)
    {
        *type = TOK_KW_CASE;
        return true;
    }
    else if (strcmp(id, "class") == 0)
    {
        *type = TOK_KW_CLASS;
        return true;
    }
    else if (strcmp(id, "extension") == 0)
    {
        *type = TOK_KW_EXTENSION;
        return true;
    }
    else if (strcmp(id, "for") == 0)
    {
        *type = TOK_KW_FOR;
        return true;
    }
    else if (strcmp(id, "List") == 0)
    {
        *type = TOK_KW_LIST;
        return true;
    }
    else if (strcmp(id, "match") == 0)
    {
        *type = TOK_KW_MATCH;
        return true;
    }
    else if (strcmp(id, "type") == 0)
    {
        *type = TOK_KW_TYPE;
        return true;
    }

    return false;
}
