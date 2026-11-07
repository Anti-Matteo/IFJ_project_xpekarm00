/**
 * @file errors.h
 * @brief Error kódy ze specifikace jazyka IFJ26
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#ifndef ERRORS_H
#define ERRORS_H

/* program je bez chyb */
#define ERR_OK 0

/* chyba v programu v rámci lexikální analýzy (chybná struktura aktuálního
lexému, komentáře nebo odsazení) */
#define ERR_LEXICAL 1
/* chyba v programu v rámci syntaktické analýzy (chybná syntaxe, chybějící
prolog, nepovolená konstrukce nebo porušení struktury odsazených bloků) */
#define ERR_SYNTAX 2

/* sémantická chyba – použití nedefinované funkce, proměnné nebo typu;
chybějící funkce s anotací @main */
#define ERR_SEMANTIC_UNDEFINED 3
/* sémantická chyba – nepovolená redefinice funkce, proměnné, typu */
#define ERR_SEMANTIC_REDEFINE 4
/* sémantická chyba – nesprávný počet nebo typ argumentů při volání funkce,
nepovolené parametry funkce s anotací @main */
#define ERR_SEMANTIC_ARGUMENTS 5
/* sémantická chyba typové kompatibility nebo odvození typu ve výrazu,
přiřazení, inicializaci, návratové hodnotě či řídicí konstrukci */
#define ERR_SEMANTIC_TYPE 6
/* sémantická chyba – pokus o zápis do nemodifikovatelné proměnné nebo
formálního parametru funkce */
#define ERR_SEMANTIC_READONLY 7
/* ostatní sémantické chyby (např. nepovolený return, nevyčerpávající match
nebo nulový krok rozsahu) */
#define ERR_SEMANTIC_OTHER 10
/* běhová sémantická chyba (index mimo řetězec, head prázdného seznamu),
nepoužívat v return, používá pouze generátor kódu */
#define ERR_SEMANTIC_RUNTIME 40

/* interní chyba překladače neovlivněná vstupním programem (např. chyba
alokace paměti) */
#define ERR_INTERNAL 99

#endif
