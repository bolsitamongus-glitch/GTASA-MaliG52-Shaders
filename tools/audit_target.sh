#!/usr/bin/env bash
set -euo pipefail
if [[ $# -ne 1 || ! -f "$1" ]]; then
  echo "Uso: $0 /ruta/a/libGTASA.so" >&2
  exit 2
fi
BIN="$1"
for tool in file readelf sha256sum; do
  command -v "$tool" >/dev/null 2>&1 || { echo "Falta herramienta: $tool" >&2; exit 3; }
done
echo "== Archivo =="; file "$BIN"
echo; echo "== SHA-256 =="; sha256sum "$BIN"
echo; echo "== Cabecera ELF =="; readelf -h "$BIN" 2>&1 | grep -E 'Class:|Data:|Type:|Machine:|Entry point' || true
echo; echo "== Dependencias DT_NEEDED =="; readelf -d "$BIN" 2>&1 | grep NEEDED || true
echo; echo "== Símbolos gráficos relevantes =="
readelf -Ws "$BIN" 2>&1 | grep -E 'blurPShader|contrastPShader|contrastVShader|gradingPShader|shadowResolvePShader|RQCreateShader|CheckCompile|ProcessShaderCache|Fog|Radiosity|RQShader.*BuildSource' || true
