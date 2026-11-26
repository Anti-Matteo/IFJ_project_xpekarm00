/**
 * @file symtable.c
 * @brief Implementace tabulky symbolů
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Maňásek [xmanass00]
 */

#include "symtable.h"
#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/** @brief Minimální počáteční kapacita tabulky (mocnina dvou) */
#define SYMTABLE_MIN_CAPACITY 8

/** @brief Čitatel a jmenovatel maximálního faktoru zaplnění (75 %) */
#define SYMTABLE_MAX_LOAD_NUM 3
#define SYMTABLE_MAX_LOAD_DEN 4

// Kontrola, že minimální kapacita je mocnina dvou.
_Static_assert((SYMTABLE_MIN_CAPACITY & (SYMTABLE_MIN_CAPACITY - 1)) == 0,
               "SYMTABLE_MIN_CAPACITY musi byt mocnina dvou!");

/**
 * @brief Vnitřní struktura tabulky symbolů
 */
struct symtable
{
    symbol_t **buckets;
    size_t capacity;
    size_t count;
};

/* --- Interní pomocné funkce --- */

/**
 * @brief Vypočítá platnou kapacitu jako mocninu dvou (min.
 * SYMTABLE_MIN_CAPACITY).
 *
 * @param req_cap Požadovaná počáteční kapacita.
 * @param out_cap Ukazatel na proměnnou pro uložení výsledné kapacity
 * (nesmí být NULL).
 * @return true Pokud byl výpočet úspěšný.
 * @return false Pokud požadovaná kapacita překročí bezpečnou hranici `SIZE_MAX
 * / 2`, kapacita by přetekla v size_t.
 */
static bool calculate_capacity(size_t req_cap, size_t *out_cap)
{
    assert(out_cap != NULL);

    if (req_cap <= SYMTABLE_MIN_CAPACITY)
    {
        *out_cap = SYMTABLE_MIN_CAPACITY;
        return true;
    }

    size_t cap = SYMTABLE_MIN_CAPACITY;
    while (cap < req_cap)
    {
        if (cap > SIZE_MAX / 2)
        {
            return false;
        }
        cap <<= 1; // cap *= 2;
    }

    *out_cap = cap;
    return true;
}

/**
 * @brief Uvolní veškerou paměť alokovanou pro jeden symbol včetně jeho dat.
 *
 * @param sym Ukazatel na uvolňovaný symbol (může být NULL).
 */
static void symbol_free(symbol_t *sym)
{
    if (!sym)
    {
        return;
    }

    if (sym->kind == SYMBOL_FUNC)
    {
        if (sym->data.func.params)
        {
            for (size_t i = 0; i < sym->data.func.param_count; i++)
            {
                free(sym->data.func.params[i].name);
            }
            free(sym->data.func.params);
        }
        free(sym->data.func.list_sizes);
    }

    free(sym->name);
    free(sym);
}

/**
 * @brief Vypočítá plný size_t hash řetězce pomocí algoritmu djb2 (bez redukce
 * kapacity).
 *
 * @param str Nulou ukončený řetězec (nesmí být NULL).
 * @return Vypočítaná hodnota hashe.
 */
static size_t hash_function(const char *str)
{
    assert(str != NULL);

    size_t hash = 5381;
    while (*str)
    {
        hash = ((hash << 5) + hash) + (unsigned char)(*str);
        str++;
    }

    return hash;
}

/**
 * @brief Najde slot s hledaným klíčem nebo první volný slot pomocí lineárního
 * sondování.
 *
 * Spoléhá na kapacitu jako mocninu 2 a maskování `(capacity - 1)`. Vyhledávání
 * smí skončit na prvním NULL pouze díky tomu, že tabulka nepodporuje mazání.
 *
 * @param table Ukazatel na tabulku symbolů (nesmí být NULL).
 * @param key Jméno hledaného/vkládaného symbolu (nesmí být NULL).
 * @return Index slotu s hledaným klíčem, index prvního volného slotu
 * nebo hodnota `capacity`, pokud je tabulka plná a klíč v ní není.
 */
static size_t find_slot(const symtable_t *table, const char *key)
{
    assert(table != NULL);
    assert(key != NULL);

    size_t hash = hash_function(key);
    size_t start_index = hash & (table->capacity - 1);

    for (size_t i = 0; i < table->capacity; i++)
    {
        size_t index = (start_index + i) & (table->capacity - 1);
        symbol_t *sym = table->buckets[index];

        if (sym == NULL || strcmp(sym->name, key) == 0)
        {
            return index;
        }
    }

    return table->capacity;
}

/**
 * @brief Vytvoří dynamicky alokovanou kopii řetězce (náhrada za ne-standardní
 * strdup).
 *
 * @param str Nulou ukončený řetězec k překopírování (nesmí být NULL).
 * @return Ukazatel na nově alokovanou kopii řetězce, nebo NULL při selhání
 * alokace.
 */
static char *str_dup(const char *str)
{
    assert(str != NULL);

    size_t len = strlen(str) + 1;
    char *copy = malloc(len);
    if (!copy)
    {
        return NULL;
    }

    memcpy(copy, str, len);
    return copy;
}

/**
 * @brief Zdvojnásobí kapacitu tabulky a přesune do nového pole ukazatele na
 * symboly.
 *
 * Symboly se nekopírují, přesouvají se jen ukazatele, takže ukazatele získané
 * dříve ze symtable_insert zůstávají platné.
 *
 * @param table Ukazatel na tabulku symbolů (nesmí být NULL).
 * @return true Pokud byla tabulka zvětšena.
 * @return false Při přetečení kapacity nebo selhání alokace.
 */
static bool rehash(symtable_t *table)
{
    assert(table != NULL);

    if (table->capacity > SIZE_MAX / 2)
    {
        return false;
    }
    size_t new_capacity = table->capacity * 2;

    symbol_t **new_buckets = calloc(new_capacity, sizeof *new_buckets);
    if (!new_buckets)
    {
        return false;
    }

    for (size_t i = 0; i < table->capacity; i++)
    {
        symbol_t *sym = table->buckets[i];
        if (sym == NULL)
        {
            continue;
        }

        size_t index = hash_function(sym->name) & (new_capacity - 1);
        while (new_buckets[index] != NULL)
        {
            index = (index + 1) & (new_capacity - 1);
        }
        new_buckets[index] = sym;
    }

    free(table->buckets);
    table->buckets = new_buckets;
    table->capacity = new_capacity;
    return true;
}

/* --- Veřejné funkce rozhraní --- */

/**
 * @brief Alokuje a inicializuje novou tabulku symbolů.
 *
 * Zaokrouhlí kapacitu na mocninu 2 (min. SYMTABLE_MIN_CAPACITY). Při selhání
 * alokace vrací NULL a bezpečně uvolní veškerou paměť.
 *
 * @param initial_capacity Požadovaná počáteční kapacita.
 * @return Ukazatel na inicializovanou tabulku, nebo NULL při selhání.
 */
symtable_t *symtable_init(size_t initial_capacity)
{
    size_t capacity;
    if (!calculate_capacity(initial_capacity, &capacity))
    {
        return NULL;
    }

    symtable_t *table = malloc(sizeof *table);
    if (!table)
    {
        return NULL;
    }

    table->buckets = calloc(capacity, sizeof(symbol_t *));
    if (!table->buckets)
    {
        free(table);
        return NULL;
    }

    table->capacity = capacity;
    table->count = 0;

    return table;
}

/**
 * @brief Uvolní tabulku symbolů a veškerou paměť, kterou vlastní.
 *
 * @param table Ukazatel na uvolňovanou tabulku symbolů (může být NULL).
 */
void symtable_free(symtable_t *table)
{
    if (!table)
    {
        return;
    }

    for (size_t i = 0; i < table->capacity; i++)
    {
        symbol_free(table->buckets[i]);
    }

    free(table->buckets);
    free(table);
}

/**
 * @brief Vyhledá symbol v tabulce podle jeho jména.
 *
 * @param table Ukazatel na tabulku symbolů (nesmí být NULL).
 * @param key Klíč vyhledávaného symbolu (nesmí být NULL).
 * @return Ukazatel na nalezený symbol, nebo `NULL`, pokud symbol neexistuje.
 */
symbol_t *symtable_search(const symtable_t *table, const char *key)
{
    assert(table != NULL);
    assert(key != NULL);

    size_t slot = find_slot(table, key);

    if (slot == table->capacity || table->buckets[slot] == NULL)
    {
        return NULL;
    }

    return table->buckets[slot];
}

/**
 * @brief Vloží nový symbol do tabulky symbolů (zpočátku typu SYMBOL_VAR s
 * vynulovanými daty).
 *
 * @param table Ukazatel na tabulku symbolů (nesmí být NULL).
 * @param key Jméno vkládaného symbolu (nesmí být NULL).
 * @param out Nesmí být NULL. Při SYMTABLE_OK se do `*out` uloží vytvořený
 * symbol, jinak se do `*out` zapíše NULL.
 * @return SYMTABLE_OK při úspěchu.
 * @return SYMTABLE_ERR_ALREADY_EXISTS při duplicitě.
 * @return SYMTABLE_ERR_ALLOC při selhání alokace.
 */
symtable_result_t symtable_insert(symtable_t *table, const char *key, symbol_t **out)
{
    assert(table != NULL);
    assert(key != NULL);
    assert(out != NULL);

    size_t slot = find_slot(table, key);

    assert(slot < table->capacity);

    if (table->buckets[slot] != NULL)
    {
        *out = NULL;
        return SYMTABLE_ERR_ALREADY_EXISTS;
    }

    // Limit zaplnění 75 %. Kapacita je mocnina dvou >= 8, takže capacity / 4 je
    // přesné a výsledek nemůže přetéct.
    if (table->count + 1 > table->capacity / SYMTABLE_MAX_LOAD_DEN * SYMTABLE_MAX_LOAD_NUM)
    {
        if (!rehash(table))
        {
            *out = NULL;
            return SYMTABLE_ERR_ALLOC;
        }
        slot = find_slot(table, key);
        assert(slot < table->capacity);
    }

    char *key_copy = str_dup(key);
    if (!key_copy)
    {
        *out = NULL;
        return SYMTABLE_ERR_ALLOC;
    }

    symbol_t *sym = calloc(1, sizeof *sym);
    if (!sym)
    {
        free(key_copy);
        *out = NULL;
        return SYMTABLE_ERR_ALLOC;
    }

    sym->name = key_copy;

    table->buckets[slot] = sym;
    table->count++;

    *out = sym;
    return SYMTABLE_OK;
}