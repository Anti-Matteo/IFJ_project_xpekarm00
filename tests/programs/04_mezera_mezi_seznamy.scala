// AI: Claude (Opus 5.5), prompt: "dokážeš udělat scala program, na kterém to ověřím?"
// Otázka: smí být mezi seznamy v definici mezera (ne nový řádek)?
import ifj26.*

def add(a: Int) (b: Int): Int = a + b

@main def run(): Unit =
  print(add(1)(2))
