import ifj26.*
def add(a: Int, b: Int): Int = a + b
@main
def main() =
    var i = 0
    while i < 3 do
        i = i + 1
    if i == 3 then
        val s = add(i, 2)
        print(s)
    else
        print("chyba")
