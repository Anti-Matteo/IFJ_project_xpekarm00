/* AI: Claude (Sonnet 5.5), prompt: "mam toto potrebuju na to testy" */
import ifj26.*
def fact(n: Int): Int =
    if n < 2 then
        return 1
    else
        val k = n - 1
        val r = fact(k)
        return n * r
@main def m(): Unit =
    val r = fact(5)
    print(r)