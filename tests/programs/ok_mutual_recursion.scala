/* AI: Claude (Sonnet 5.5), prompt: "mam toto potrebuju na to testy" */
import ifj26.*
def ping(n: Int): Int =
    if n < 1 then
        return 0
    else
        val k = n - 1
        val r = pong(k)
        return r
def pong(n: Int): Int =
    if n < 1 then
        return 1
    else
        val k = n - 1
        val r = ping(k)
        return r
@main def m(): Unit =
    val r = ping(4)
    print(r)