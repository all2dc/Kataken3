#!/bin/bash
# Das ROMs ao disco do Dreamcast. Uso: bash ferramentas/dc/gerar.sh    (Git Bash no Windows, com WSL; ou direto no Linux)
# KATAKEN_DISTRO escolhe a distribuicao do WSL. Requisitos: LEIA-ME.md.
set -e; cd "$(dirname "$0")/../.."
case $(pwd) in *" "*) echo "o caminho do projeto nao pode ter espacos: $(pwd)"; exit 1;; esac
bash ferramentas/traduzir.sh; S=build/kataken3; rm -f build/kataken3.cdi; R=0
echo "compilando e montando o disco"
if command -v wsl >/dev/null; then W=$(pwd -W | sed 's#^\(.\):#/mnt/\L\1#'); MSYS_NO_PATHCONV=1 wsl -d "${KATAKEN_DISTRO:-Ubuntu-24.04}" -- bash "$W/ferramentas/dc/compilar.sh" "$W/$S" > build/compilar.log 2>&1 || R=1
else bash ferramentas/dc/compilar.sh "$(pwd)/$S" > build/compilar.log 2>&1 || R=1; fi
tr -d '\0' < build/compilar.log > build/compilar.txt
[ $R = 0 ] && [ -f $S.cdi ] || { tail -20 build/compilar.txt; echo "falhou: veja build/compilar.txt"; exit 1; }
echo "pronto: $S.cdi (contem dados da sua ROM: nao distribua)"
