#!/bin/bash
# Compila para o Dreamcast e monta o disco. Roda no Linux ou WSL; chamado por gerar.sh. Uso: compilar.sh SAIDA(sem extensao) [opcoes do gcc]
# KOS_ENV e MKDCDISC trocam o ambiente do KallistiOS e o gerador de disco. Os objetos e uma copia dos dados do disco ficam em ~/kataken3.
R=$(cd "$(dirname "$0")/../.." && pwd); S=${1:?falta a saida}; shift; . "${KOS_ENV:-$HOME/dc/kos/environ.sh}"; M=${MKDCDISC:-$HOME/dc/mkdcdisc/builddir/mkdcdisc}
O=${HOME:?}/kataken3/$(echo "$R $*" | md5sum | cut -c1-12); mkdir -p "$O" && cd "$O" || exit 1
export F="$KOS_CFLAGS -fwrapv -fno-strict-aliasing -w $* -DDC -DH8_TRADUZIDO -DLIVRE -I$R/plataforma -I$R/build/jogo -I$R/terceiros/gte" O R PATH=$PATH:$KOS_BASE/utils/build_wrappers
H=$(ls -t $R/terceiros/gte/*.h $R/plataforma/*.h $R/plataforma/dc/*.h $R/build/jogo/jogo.h | head -1); G=$(ls -t $R/plataforma/mips.h $R/plataforma/gte_rapido.h $R/build/jogo/jogo.h | head -1); export H G
compilar(){ f=$1; o=$O/$(basename $f).o; case $f in */build/jogo/*) h=$G;; *) h=$H;; esac; [ $o -nt $f ] && [ $o -nt $h ] && return 0
  case $f in *.cpp) kos-c++ $F -std=gnu++20 -fno-exceptions -fno-rtti -c $f -o $o;; *) kos-cc $F -c $f -o $o;; esac; }
export -f compilar
P=$R/plataforma; L=$O/fontes.txt; ls $R/build/jogo/*.c $R/build/jogo_h8/h8_t.c $P/{nucleo,mdec,h8,gte_rapido}.c $P/gte_ponte.cpp $R/terceiros/gte/gte.cpp $P/dc/*.c > $L || exit 1
xargs -P "$(nproc)" -I{} bash -c 'compilar {}' < $L || exit 1
kos-c++ $F -o jogo.elf $(sed 's#.*/##; s#$#.o#' $L) || exit 1      # so os objetos das fontes atuais
set -e; mkdir -p disco; cd disco
cp $R/dados/banks.bin BANCOS.BIN; cp $R/dados/main.bin ROM.BIN; cp $R/dados/jogo.bin JOGO.BIN; cp $R/dados/eeprom.bin EEPROM.BIN; cp $R/rom/tet1vere.11s H8.BIN
cat $R/rom/tet1wave0.5 $R/rom/tet1wave1.4 > ONDAS.BIN
python3 -c "import struct,sys;w=[int(x) for l in open(sys.argv[1]) if l[0]!='#' for x in l.split()];open('ONDAS.LST','wb').write(struct.pack('<%dH'%len(w),*w))" $R/enderecos/ondas.txt
$M -v 0 -e $O/jogo.elf $(for x in BANCOS.BIN EEPROM.BIN H8.BIN JOGO.BIN ONDAS.BIN ROM.BIN ONDAS.LST; do echo -f $x; done) -o $S.cdi -n "KATAKEN3" -N; [ -f $S.cdi ]
