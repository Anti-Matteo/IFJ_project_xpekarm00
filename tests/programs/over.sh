#!/bin/sh
# AI: Claude (Opus 5.5), prompt: "dokážeš udělat scala program, na kterém to ověřím?"
# Použití: sh over.sh cesta/k/ifj26.scala
IFJ26="${1:-ifj26.scala}"
for f in 0*.scala; do
    echo "=== $f ==="
    scala run "$IFJ26" "$f"
    echo "--- exit: $?"
    echo
done
