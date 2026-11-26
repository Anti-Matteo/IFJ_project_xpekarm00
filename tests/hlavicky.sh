#!/bin/bash
# AI: Claude (Opus 5.5), prompt: "dokážeš mi napsat testy hlaviček pro implementaci PARAMLISTS v parseru"
#
# Testy hlaviček funkcí pro IFJ-59 (PARAMLISTS – parser) pod valgrindem.
# Spouštět z kořene repozitáře po `make`:   bash hlavicky.sh
#
# main.c pouští celý řetězec parser -> sémantika -> generátor, takže
# valgrind běží s -q: když nic nevypíše, nejsou žádné chyby ani úniky.

BIN="$(dirname "$0")/../ifj_projekt"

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

# run <název> <očekávání: ok|2> ; program čte ze stdin funkce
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

    if [ "$expect" = "2" ]; then
        [ "$rc" -eq 2 ] && ok=1 || ok=0
    else
        [ "$rc" -ne 2 ] && ok=1 || ok=0
    fi
    [ -n "$vg_out" ] && ok=0

    if [ "$ok" -eq 1 ]; then
        echo "OK    $name (exit $rc)"
        pass=$((pass + 1))
    else
        echo "FAIL  $name (exit $rc, cekano: $expect)"
        [ -n "$vg_out" ] && echo "$vg_out" | sed 's/^/      /'
        fail=$((fail + 1))
    fi
}

# ---------- mají projít parserem (exit != 2) ----------

run nula_seznamu_s_typem ok <<'EOF'
import ifj26.*
def answer: Int = 42
@main def run(): Unit =
  print(1)
EOF

run nula_seznamu_bez_typu ok <<'EOF'
import ifj26.*
def f = 1
@main def run(): Unit =
  print(1)
EOF

run jeden_prazdny ok <<'EOF'
import ifj26.*
def f(): Int = 1
@main def run(): Unit =
  print(1)
EOF

run tri_seznamy ok <<'EOF'
import ifj26.*
def add(a: Int)(b: Int)(c: Int): Int = a + b + c
@main def run(): Unit =
  print(1)
EOF

run prazdny_a_plny ok <<'EOF'
import ifj26.*
def offset()(value: Int): Int = value + 1
@main def run(): Unit =
  print(1)
EOF

run mezera_mezi_seznamy ok <<'EOF'
import ifj26.*
def add(a: Int) (b: Int): Int = a + b
@main def run(): Unit =
  print(1)
EOF

run main_bez_seznamu ok <<'EOF'
import ifj26.*
@main def run: Unit =
  print(1)
EOF

run main_dva_prazdne ok <<'EOF'
import ifj26.*
@main def run()(): Unit =
  print(1)
EOF

run spec_priklad ok <<'EOF'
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

# ---------- mají skončit chybou 2 ----------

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
echo "Proslo: $pass, selhalo: $fail"
[ "$fail" -eq 0 ]