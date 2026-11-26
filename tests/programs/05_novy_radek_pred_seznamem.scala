// AI: Claude (Opus 5.5), prompt: "dokážeš udělat scala program, na kterém to ověřím?"
// Otázka: smí být mezi jménem funkce a prvním seznamem konec řádku?
// Podle spec 1.2 / 5.10 čekám chybu (2), ale ověř.
import ifj26.*

def f
  (a: Int): Int = a

@main def run(): Unit =
  print(f(1))
