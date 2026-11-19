/* AI: Claude (Sonnet 5.5), prompt: "mam toto potrebuju na to testy" */
import ifj26.*
def twice(a: Int): Int = a * 2
@main def m(): Unit =
    val r = twice("x")
    print(r)