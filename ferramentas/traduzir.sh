#!/bin/bash
# Das ROMs ao codigo C, em build/. Uso: bash ferramentas/traduzir.sh
set -e; cd "$(dirname "$0")/.."; mkdir -p build
PY=${PYTHON:-}; for p in python3 python; do [ -n "$PY" ] || { "$p" -c "import sys;sys.exit(sys.version_info<(3,10))" 2>/dev/null && PY=$p; }; done
[ -n "$PY" ] || { echo "precisa do Python 3.10 ou mais novo"; exit 1; }
echo "conferindo as ROMs"; "$PY" ferramentas/preparar.py
echo "traduzindo o programa principal"; "$PY" ferramentas/switches.py > build/traduzir.txt; "$PY" ferramentas/tradutor.py --saida build/jogo >> build/traduzir.txt
echo "traduzindo o programa de som"; "$PY" ferramentas/h8c.py rom/tet1vere.11s build/jogo_h8/h8_t.c enderecos/h8.txt >> build/traduzir.txt
