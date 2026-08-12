#!/usr/bin/env bash
#
# Gera data/ (a imagem do LittleFS) a partir de web/.
#
#   - html/css/js vao nas DUAS versoes: o original e o .gz. O firmware manda
#     o .gz so' para quem enviou "Accept-Encoding: gzip" e cai no original
#     para o resto (ver src/fs/storage.c). Clientes limitados, como o
#     navegador de captive portal do Android, precisam do original.
#   - imagens, audio e fontes sao copiados como estao
#   - a fonte de maquina de escrever e' extraida de Fonts/*.zip
#
# Depois deste script: pio run -t uploadfs
set -euo pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WEB="$RAIZ/web"
DATA="$RAIZ/data"
FONTE_ZIP="$RAIZ/Fonts/remingtoned_type.zip"
FONTE_TTF="Remingtoned Type.ttf"

echo ">> limpando $DATA"
rm -rf "$DATA"
mkdir -p "$DATA"

# --- texto: original + comprimido ------------------------------------
echo ">> html/css/js (original + .gz)"
cd "$WEB"
find . -type f \( -name '*.html' -o -name '*.css' -o -name '*.js' \) | while read -r arquivo; do
    destino="$DATA/${arquivo#./}"
    mkdir -p "$(dirname "$destino")"
    cp "$arquivo" "$destino"
    gzip -9 -c "$arquivo" > "$destino.gz"
    printf '   %-28s %6s -> %s\n' "${arquivo#./}" \
        "$(stat -c%s "$arquivo")" "$(stat -c%s "$destino.gz")"
done

# --- binarios: copia -------------------------------------------------
echo ">> copiando imagens, audio e fontes"
for pasta in img audio fonts; do
    if [ -d "$WEB/$pasta" ]; then
        mkdir -p "$DATA/$pasta"
        cp -r "$WEB/$pasta/." "$DATA/$pasta/"
    fi
done

# --- fonte -----------------------------------------------------------
if [ ! -f "$DATA/fonts/remingtoned.ttf" ]; then
    if [ -f "$FONTE_ZIP" ]; then
        echo ">> extraindo a fonte de $(basename "$FONTE_ZIP")"
        mkdir -p "$DATA/fonts"
        unzip -p "$FONTE_ZIP" "$FONTE_TTF" > "$DATA/fonts/remingtoned.ttf"
    else
        echo "!! $FONTE_ZIP nao encontrado - o site vai cair na fonte monoespacada do sistema"
    fi
fi

echo
echo ">> data/ pronto: $(du -sh "$DATA" | cut -f1)"
echo "   agora rode: pio run -t uploadfs"
