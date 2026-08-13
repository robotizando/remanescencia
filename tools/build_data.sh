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

# --- audio: confere, nao reconverte ----------------------------------
# De proposito so' valida. Reconverter ADPCM->ADPCM a cada build seria
# perda de geracao em cima de um arquivo que ja' esta' certo. O firmware
# le block_align do proprio cabecalho, entao o tamanho do bloco pode ser
# qualquer um (256 do make_audio.sh, 512 de outros editores) - o que ele
# nao aceita e' outro codec, estereo ou taxa fora de AUDIO_SAMPLE_RATE_HZ.
MUSICA="$DATA/audio/musica.wav"
if [ -f "$MUSICA" ]; then
    if command -v ffprobe > /dev/null 2>&1; then
        # Um campo por chamada: o ffprobe imprime na ordem interna do stream,
        # nao na ordem pedida em -show_entries.
        probe() {
            ffprobe -v error -select_streams a:0 -show_entries "stream=$1" \
                -of default=noprint_wrappers=1:nokey=1 "$MUSICA" 2>/dev/null || true
        }
        codec="$(probe codec_name)"
        canais="$(probe channels)"
        taxa="$(probe sample_rate)"

        if [ "$codec" = "adpcm_ima_wav" ] && [ "$canais" = "1" ] && [ "$taxa" = "16000" ]; then
            echo "   audio/musica.wav  IMA ADPCM mono 16 kHz - ok"
        else
            echo "!! audio/musica.wav esta' em ${codec:-?} / ${canais:-?} canal(is) / ${taxa:-?} Hz"
            echo "   o firmware espera IMA ADPCM mono 16 kHz - rode: tools/make_audio.sh <arquivo>"
        fi
    else
        echo "   (ffprobe nao encontrado - pulando a conferencia do audio)"
    fi
else
    echo "!! web/audio/musica.wav nao existe - o OBJETO 05 vai ficar mudo"
    echo "   rode: tools/make_audio.sh <arquivo-de-audio>"
fi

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
