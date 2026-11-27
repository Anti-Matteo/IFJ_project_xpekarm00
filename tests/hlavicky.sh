#!/bin/bash
# Celkové testy rozšíření PARAMLISTS (spec 5.10): parser, sémantika,
# generátor a (pokud je k dispozici ic26int) i běh vygenerovaného kódu.
#
# Spuštění po `make`:
#   bash tests/hlavicky.sh
#   IC26INT=./ic26int bash tests/hlavicky.sh

SCRIPT_DIR="$(dirname "$0")"
if [ -x "$SCRIPT_DIR/../ifj_projekt" ]; then
    BIN="$SCRIPT_DIR/../ifj_projekt"
else
    BIN="$SCRIPT_DIR/ifj_projekt"
fi

if [ -z "${IC26INT:-}" ]; then
    if command -v ic26int >/dev/null 2>&1; then
        IC26INT="$(command -v ic26int)"
    elif [ -x "$SCRIPT_DIR/../ic26int" ]; then
        IC26INT="$SCRIPT_DIR/../ic26int"
    elif [ -x "$SCRIPT_DIR/ic26int" ]; then
        IC26INT="$SCRIPT_DIR/ic26int"
    fi
fi

if ! command -v valgrind >/dev/null 2>&1; then
    echo "CHYBA: valgrind neni nainstalovany (Ubuntu/WSL: sudo apt install valgrind)" >&2
    exit 1
fi
if [ ! -x "$BIN" ]; then
    echo "CHYBA: nenalezen spustitelny $BIN (spust nejdriv make)" >&2
    exit 1
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

pass=0
fail=0
skip_e2e=0

# run <název> <přesný očekávaný exit kód>
run() {
    name=$1
    expect=$2
    file="$TMP/$name.scala"
    cat > "$file"

    valgrind -q --leak-check=full --show-leak-kinds=all --track-origins=yes \
        --log-file="$TMP/vg.log" "$BIN" < "$file" >/dev/null 2>&1
    rc=$?
    if [ -f "$TMP/vg.log" ]; then
        vg_out=$(cat "$TMP/vg.log")
        rm -f "$TMP/vg.log"
    else
        vg_out="valgrind nevytvoril log (exit $rc)"
    fi

    [ "$rc" -eq "$expect" ] && [ -z "$vg_out" ] && ok=1 || ok=0

    if [ "$ok" -eq 1 ]; then
        echo "OK    $name (exit $rc)"
        pass=$((pass + 1))
    else
        echo "FAIL  $name (exit $rc, cekano: $expect)"
        [ -n "$vg_out" ] && echo "$vg_out" | sed 's/^/      /'
        fail=$((fail + 1))
    fi
}

# run_e2e <název> <očekávaný stdout z ic26int>
run_e2e() {
    name=$1
    expect_out=$2
    file="$TMP/$name.scala"
    code="$TMP/$name.ifjcode"
    cat > "$file"

    valgrind -q --leak-check=full --show-leak-kinds=all --track-origins=yes \
        --log-file="$TMP/vg.log" "$BIN" < "$file" > "$code" 2>/dev/null
    rc=$?
    if [ -f "$TMP/vg.log" ]; then
        vg_out=$(cat "$TMP/vg.log")
        rm -f "$TMP/vg.log"
    else
        vg_out="valgrind nevytvoril log (exit $rc)"
    fi

    if [ "$rc" -ne 0 ] || [ -n "$vg_out" ]; then
        echo "FAIL  $name (preklad exit $rc, cekano: 0)"
        [ -n "$vg_out" ] && echo "$vg_out" | sed 's/^/      /'
        fail=$((fail + 1))
        return
    fi

    if [ -z "${IC26INT:-}" ] || [ ! -x "$IC26INT" ]; then
        echo "OK*   $name (preklad exit 0, ic26int nenalezen)"
        pass=$((pass + 1))
        skip_e2e=$((skip_e2e + 1))
        return
    fi

    actual_out=$("$IC26INT" "$code" 2>"$TMP/int.err")
    int_rc=$?
    if [ "$int_rc" -eq 0 ] && [ "$actual_out" = "$expect_out" ]; then
        echo "OK    $name (exit 0, vystup: '$actual_out')"
        pass=$((pass + 1))
    else
        echo "FAIL  $name (ic26int exit $int_rc, vystup: '$actual_out', cekano: '$expect_out')"
        [ -s "$TMP/int.err" ] && sed 's/^/      /' "$TMP/int.err"
        fail=$((fail + 1))
    fi
}

echo "=== 1. End-to-end funkcni testy (exit 0 + vystup) ==="

run_e2e spec_5_10_priklad "86" <<'EOF'
import ifj26.*
def answer: Int = 42
def answerWithParens(): Int = 42
def add(a: Int)(b: Int)(c: Int): Int = a + b + c
def offset()(value: Int): Int = value + 1
@main def run(): Unit =
  val x = answer
  val y = answerWithParens()
  val sum = add(x)(y)(1)
  val result = offset()(sum)
  print(result)
EOF

run_e2e bezparametricka_opakuje_vyhodnoceni "PP2" <<'EOF'
import ifj26.*
def ping: Int =
  print("P")
  1
@main def run(): Unit =
  val res = ping + ping
  print(res)
EOF

run_e2e poradi_vyhodnoceni_seznamu "123B6" <<'EOF'
import ifj26.*
def p1: Int =
  print("1")
  1
def p2: Int =
  print("2")
  2
def p3: Int =
  print("3")
  3
def f(a: Int)(b: Int)(c: Int): Int =
  print("B")
  a + b + c
@main def run(): Unit =
  val r = f(p1)(p2)(p3)
  print(r)
EOF

run_e2e dopredne_volani_a_odvozeni_typu "52" <<'EOF'
import ifj26.*
@main def run(): Unit =
  val x = late + 10
  print(x)
def late = 42
EOF

run_e2e prazdne_seznamy_uprostred_a_na_konci "7" <<'EOF'
import ifj26.*
def g()(a: Int)(): Int = a
@main def run(): Unit =
  print(g()(7)())
EOF

run_e2e konverze_int_double_napric_seznamy "6" <<'EOF'
import ifj26.*
def sum3(a: Int)(b: Double)(c: Double): Double = a + b + c
@main def run(): Unit =
  val r = sum3(1)(2)(3)
  print(toInt(r))
EOF

run_e2e shadowing_bezparametricke_funkce "43" <<'EOF'
import ifj26.*
def answer: Int = 42
@main def run(): Unit =
  val answer = answer + 1
  print(answer)
EOF

run_e2e bezparametricka_ve_vyrazech_a_argumentech "85" <<'EOF'
import ifj26.*
def answer: Int = 42
def add(a: Int)(b: Int)(c: Int): Int = a + b + c
@main def run(): Unit =
  val r = add(answer)(answer + 0)(1)
  print(r)
EOF

run_e2e rekurze_bezparametricke_s_typem "5" <<'EOF'
import ifj26.*
def rec: Int =
  if false then
    return rec
  else
    return 5
@main def run(): Unit =
  print(rec)
EOF

echo
echo "=== 2. Platne hlavicky z parseru (exit 0) ==="

run nula_seznamu_s_typem 0 <<'EOF'
import ifj26.*
def answer: Int = 42
@main def run(): Unit =
  print(1)
EOF

run nula_seznamu_bez_typu 0 <<'EOF'
import ifj26.*
def f = 1
@main def run(): Unit =
  print(1)
EOF

run jeden_prazdny 0 <<'EOF'
import ifj26.*
def f(): Int = 1
@main def run(): Unit =
  print(1)
EOF

run tri_seznamy 0 <<'EOF'
import ifj26.*
def add(a: Int)(b: Int)(c: Int): Int = a + b + c
@main def run(): Unit =
  print(1)
EOF

run prazdny_a_plny 0 <<'EOF'
import ifj26.*
def offset()(value: Int): Int = value + 1
@main def run(): Unit =
  print(1)
EOF

run mezera_mezi_seznamy 0 <<'EOF'
import ifj26.*
def add(a: Int) (b: Int): Int = a + b
@main def run(): Unit =
  print(1)
EOF

run main_bez_seznamu 0 <<'EOF'
import ifj26.*
@main def run: Unit =
  print(1)
EOF

run main_dva_prazdne 0 <<'EOF'
import ifj26.*
@main def run()(): Unit =
  print(1)
EOF

echo
echo "=== 3. Syntakticke chyby (exit 2) ==="

run novy_radek_pred_seznamem 2 <<'EOF'
import ifj26.*
def f
  (a: Int): Int = a
@main def run(): Unit =
  print(1)
EOF

run novy_radek_bez_odsazeni 2 <<'EOF'
import ifj26.*
def f
(a: Int): Int = a
@main def run(): Unit =
  print(1)
EOF

run chyba_ve_druhem_seznamu 2 <<'EOF'
import ifj26.*
def f(a: Int)(b: ): Int = 1
@main def run(): Unit =
  print(1)
EOF

run chyba_ve_tretim_seznamu 2 <<'EOF'
import ifj26.*
def f(a: Int)(b: Int)(c Int): Int = 1
@main def run(): Unit =
  print(1)
EOF

run neuzavreny_seznam 2 <<'EOF'
import ifj26.*
def f(a: Int)(b: Int: Int = 1
@main def run(): Unit =
  print(1)
EOF

echo
echo "=== 4. Semanticke chyby: redefinice (exit 4) ==="

run err4_duplicitni_param_ve_2_seznamu 4 <<'EOF'
import ifj26.*
def f(a: Int)(a: Int): Int = a
@main def run(): Unit =
  print(1)
EOF

run err4_duplicitni_param_1_a_3_seznam 4 <<'EOF'
import ifj26.*
def f(a: Int)(b: Int)(a: Int): Int = a + b
@main def run(): Unit =
  print(1)
EOF

run err4_redefinice_bezparametricke_funkce 4 <<'EOF'
import ifj26.*
def a: Int = 1
def a: Int = 2
@main def run(): Unit =
  print(1)
EOF

echo
echo "=== 5. Semanticke chyby: seznamy a argumenty (exit 5) ==="

run err5_zavorky_u_bezparametricke 5 <<'EOF'
import ifj26.*
def answer: Int = 42
@main def run(): Unit =
  val x = answer()
  print(x)
EOF

run err5_hole_jmeno_u_funkce_se_zavorkami 5 <<'EOF'
import ifj26.*
def foo(): Int = 42
@main def run(): Unit =
  val x = foo
  print(x)
EOF

run err5_vynechany_prazdny_seznam 5 <<'EOF'
import ifj26.*
def offset()(value: Int): Int = value + 1
@main def run(): Unit =
  val x = offset(10)
  print(x)
EOF

run err5_castecna_aplikace 5 <<'EOF'
import ifj26.*
def add(a: Int)(b: Int)(c: Int): Int = a + b + c
@main def run(): Unit =
  val x = add(1)(2)
  print(x)
EOF

run err5_moc_seznamu 5 <<'EOF'
import ifj26.*
def add(a: Int)(b: Int): Int = a + b
@main def run(): Unit =
  val x = add(1)(2)(3)
  print(x)
EOF

run err5_spatny_pocet_arg_v_druhem_seznamu 5 <<'EOF'
import ifj26.*
def add(a: Int)(b: Int)(c: Int): Int = a + b + c
@main def run(): Unit =
  val x = add(1)(2, 3)(4)
  print(x)
EOF

run err5_spatny_typ_v_druhem_seznamu 5 <<'EOF'
import ifj26.*
def add(a: Int)(b: Int)(c: Int): Int = a + b + c
@main def run(): Unit =
  val x = add(1)("ahoj")(3)
  print(x)
EOF

run err5_hole_volani_vestavene_funkce 5 <<'EOF'
import ifj26.*
@main def run(): Unit =
  val x = readInt
  print(x)
EOF

run err5_dva_seznamy_u_vestavene_funkce 5 <<'EOF'
import ifj26.*
@main def run(): Unit =
  print(1)()
EOF

echo
echo "=== 6. Semanticke chyby: rekurze a typy (exit 6) ==="

run err6_prima_rekurze_bezparametricke_bez_typu 6 <<'EOF'
import ifj26.*
def a = a
@main def run(): Unit =
  print(1)
EOF

run err6_neprima_rekurze_bezparametricke_bez_typu 6 <<'EOF'
import ifj26.*
def a = b
def b = a
@main def run(): Unit =
  print(1)
EOF

run err6_spatny_typ_bezparametricke_ve_vyrazu 6 <<'EOF'
import ifj26.*
def text = "ahoj"
@main def run(): Unit =
  val x = text + 1
  print(x)
EOF

echo
echo "=== 7. Semanticke chyby: zapis do nemodifikovatelneho (exit 7) ==="

run err7_prirazeni_do_parametru_druheho_seznamu 7 <<'EOF'
import ifj26.*
def f(a: Int)(b: Int): Unit =
  b = 5
@main def run(): Unit =
  f(1)(2)
EOF

run err7_prirazeni_do_bezparametricke_funkce 7 <<'EOF'
import ifj26.*
def answer: Int = 42
@main def run(): Unit =
  answer = 10
EOF

echo
echo "Proslo: $pass, selhalo: $fail"
if [ "$skip_e2e" -gt 0 ]; then
    echo "Poznamka: $skip_e2e e2e testu overilo jen preklad (nastav IC26INT=/cesta/k/ic26int pro overeni vystupu)."
fi
[ "$fail" -eq 0 ]