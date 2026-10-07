/**
 * @brief Alokuje a inicializuje novou tabulku symbolů
 * @param initial_capacity Počáteční kapacita tabulky
 * @return Ukazatel na vytvořenou tabulku, nebo NULL při selhání alokace
 */
symtable_t *symtable_init(size_t initial_capacity);

/**
 * @brief Zruší tabulku symbolů a uvolní veškerou jí alokovanou paměť
 * @param table Ukazatel na rušenou tabulku
 */
void symtable_free(symtable_t *table);

/**
 * @brief Vloží nový klíč do tabulky symbolů a vrátí ukazatel na vytvořenou
 * položku
 * @param table Ukazatel na tabulku symbolů
 * @param key Identifikátor symbolu
 * @param out Výstupní ukazatel, do kterého se uloží adresa vytvořeného symbolu
 * @return true při úspěšném vložení,
 * @return false pokud klíč již existuje nebo selhala alokace
 */
bool symtable_insert(symtable_t *table, const char *key, symbol_t **out);

/**
 * @brief Vyhledá symbol v tabulce podle zadaného klíče
 * @param table Ukazatel na tabulku symbolů
 * @param key Vyhledávaný identifikátor
 * @return Ukazatel na nalezený symbol, nebo NULL pokud nebyl nalezen
 */
symbol_t *symtable_search(const symtable_t *table, const char *key);

/**
 * @brief Odstraní symbol se zadaným klíčem z tabulky
 * @param table Ukazatel na tabulku symbolů
 * @param key Identifikátor symbolu k odstranění
 * @return true pokud byl symbol nalezen a odstraněn
 * @return false při všech ostatních
 */
bool symtable_remove(symtable_t *table, const char *key);