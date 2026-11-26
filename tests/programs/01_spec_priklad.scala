// AI: Claude (Opus 5.5), prompt: "dokážeš udělat scala program, na kterém to ověřím?"
// Příklad ze spec 5.10, očekávaný výstup: 86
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
