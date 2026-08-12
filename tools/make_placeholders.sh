#!/usr/bin/env bash
#
# Gera imagens provisorias para web/img/, para o site ficar navegavel antes
# das fotos reais dos objetos existirem.
#
# Para usar as fotos de verdade, e' so' salvar por cima:
#   ffmpeg -i foto.jpg -vf "scale=800:-1" -q:v 80 web/img/1.webp
set -euo pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
IMG="$RAIZ/web/img"
FONTE="$RAIZ/.pio/fonte-placeholder.ttf"

mkdir -p "$IMG"

# A fonte sai do zip so' para desenhar o texto da imagem provisoria.
if [ ! -f "$FONTE" ]; then
    mkdir -p "$(dirname "$FONTE")"
    unzip -p "$RAIZ/Fonts/remingtoned_type.zip" "Remingtoned Type.ttf" > "$FONTE"
fi

nomes=(
    "OBJETO No 01|VENTOINHA DE FONTE DE PC"
    "OBJETO No 02|LAMPADA"
    "OBJETO No 03|MAQUINA DE FUMACA"
    "OBJETO No 04|LEITOR DE CD"
    "OBJETO No 05|CAIXA DE SOM"
)

for i in "${!nomes[@]}"; do
    n=$((i + 1))
    titulo="${nomes[$i]%%|*}"
    nome="${nomes[$i]##*|}"

    ffmpeg -hide_banner -loglevel error -y \
        -f lavfi -i "color=c=0x17150f:s=800x600" \
        -vf "drawtext=fontfile='$FONTE':text='$titulo':fontcolor=0xc08a3e:fontsize=26:x=(w-tw)/2:y=250,\
drawtext=fontfile='$FONTE':text='$nome':fontcolor=0x8b8272:fontsize=20:x=(w-tw)/2:y=300,\
drawbox=x=40:y=40:w=720:h=520:color=0x2e2a20:t=1" \
        -frames:v 1 -c:v libwebp -q:v 80 \
        "$IMG/$n.webp"

    echo ">> $IMG/$n.webp"
done

echo
echo "Imagens provisorias criadas. Substitua por fotos reais dos objetos."
