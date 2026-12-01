#!/bin/sh
# Gera o relatorio de memoria do build RSDKv4 PSP (rodar na raiz do repositorio).
# Os simbolos vem dos arquivos .obj, porque o ELF final sai sem simbolos.
OUT=build-rsdkv4/memoria.txt
{
echo "=== secoes do ELF (bytes) ==="
psp-size -A build-rsdkv4/RSDKv4 | grep -E "text|data|bss|Total"
echo
echo "=== maiores simbolos: tamanho_em_hex tipo nome (b=bss, d=data) ==="
find build-rsdkv4 -name "*.obj" | xargs psp-nm -C -S --defined-only 2>/dev/null \
  | awk 'NF>=4 && $3 ~ /^[bBdDcC]$/ { print $2, $3, $4, $5, $6 }' \
  | sort -r | head -80
} > "$OUT" 2>&1
