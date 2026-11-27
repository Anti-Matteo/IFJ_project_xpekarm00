NL = "had\_newline == true"

expr je výraz zpracovaný precedenční analýzou

expr výraz obsahuje i volání funkcí (s více seznamy) a booleovské literály a operátory.

Token smí mít NL jen tam, kde to pravidla výslovně uvádí (NL, začátek příkazu v statement\_list, TOK\_INDENT, TOK\_DEDENT). Jinde je NL chyba 2, jediná výjimka je NL uvnitř závorek.

args\_lists je volaný z expr, při ID a ( bez NL.

\-----------------------------------------------------------------------------------------------------



(1) program -> TOK\_KW\_IMPORT TOK\_ID TOK\_PERIOD TOK\_STAR function\_list TOK\_EOF // TOK\_ID musí mít hodnotu ifj26

(2) function\_list -> function function\_list

(3)               | // ε (epsilon - konec souboru)

(4) function -> NL opt\_main TOK\_KW\_DEF TOK\_ID param\_lists opt\_type TOK\_ASSIGN function\_body

(5) opt\_main -> TOK\_MAIN opt\_main\_suffix

(6)          | // ε

(7) opt\_main\_suffix -> NL

(8)                 | // ε (pokud je def na stejném řádku)

(9) opt\_type -> TOK\_COLON type

(10)         | // ε (typ lze v určitých případech odvodit)

(11) param\_lists -> TOK\_LPAR param\_list TOK\_RPAR param\_lists

(12)              | // ε

(13) param\_list -> param non\_empty\_param\_list\_opt

(14)             | // ε (prázdný seznam parametrů)

(15) non\_empty\_param\_list\_opt -> TOK\_COMMA after\_comma

(16)                           | // ε

(17) after\_comma -> param non\_empty\_param\_list\_opt

(18)              | NL // ε // Koncová čárka před novým řádkem. Uvnitř závorek NL nikde nevadí, ale pořád se počítá pro pravidlo o koncové čárce

(19) param -> TOK\_ID TOK\_COLON type

(20) type -> TOK\_KW\_INT

(21)       | TOK\_KW\_DOUBLE

(22)       | TOK\_KW\_STRING

(23)       | TOK\_KW\_UNIT

(24)       | TOK\_KW\_BOOLEAN

(25) function\_body -> block

(26)                | inline\_expr

(27) block -> TOK\_INDENT statement\_list TOK\_DEDENT

(28) statement\_list -> statement after\_statement\_end

(29) after\_statement\_end -> TOK\_SEMI after\_semi

(30)                     | NL statement\_list

(31)                     | // ε

(32) after\_semi -> statement\_list

(33)             | // ε

(34) statement -> TOK\_KW\_VAL TOK\_ID opt\_type TOK\_ASSIGN inline\_expr

(35)             | TOK\_KW\_VAR TOK\_ID opt\_type TOK\_ASSIGN inline\_expr

(36)             | TOK\_ID TOK\_ASSIGN inline\_expr // rozlišují se podle dvou tokenů (peek(1))

(37)             | expr // rozlišují se podle dvou tokenů (peek(1))

(38)             | TOK\_KW\_RETURN after\_return

(39)             | if\_branch

(40)             | TOK\_KW\_WHILE expr TOK\_KW\_DO block

(41) if\_branch -> TOK\_KW\_IF expr TOK\_KW\_THEN block else\_branch

(42) else\_branch -> NL TOK\_KW\_ELSE after\_else

(43)              | // ε

(44) after\_else -> if\_branch

(45)             | block

(46) after\_return -> inline\_expr

(47)               | // ε // když další token je ;, DEDENT nebo má NL

(48) args\_lists -> TOK\_LPAR arg\_list TOK\_RPAR args\_lists\_continue

(49) args\_lists\_continue -> TOK\_LPAR arg\_list TOK\_RPAR args\_lists\_continue

(50)                      | // ε

(51) arg\_list -> arg non\_empty\_arg\_list\_opt

(52)           | // ε

(53) non\_empty\_arg\_list\_opt -> TOK\_COMMA args\_after\_comma

(54)                          | // ε

(55) args\_after\_comma -> arg non\_empty\_arg\_list\_opt

(56)                   | NL // ε // Koncová čárka před novým řádkem. Uvnitř závorek NL nikde nevadí, ale pořád se počítá pro pravidlo o koncové čárce

(57) arg -> expr

(58) inline\_expr -> expr // první token nesmí mít NL

