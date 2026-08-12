#!/usr/bin/env bash
#
# Converte qualquer arquivo de audio para o formato que a caixa de som toca:
# WAV IMA ADPCM 4-bit, 16 kHz, mono, blocos de 256 bytes.
#
#   ~8 KB/s  ->  1 minuto de musica ~= 480 KB
#
# Uso: tools/make_audio.sh musica-original.mp3
set -euo pipefail

if [ $# -lt 1 ]; then
    echo "uso: $0 <arquivo-de-audio>" >&2
    exit 1
fi

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SAIDA="$RAIZ/web/audio/musica.wav"

mkdir -p "$(dirname "$SAIDA")"

# -ac 1        mono (o decoder do firmware espera um canal so')
# -ar 16000    casa com AUDIO_SAMPLE_RATE_HZ em src/app_config.h
# -block_size  256 bytes = 505 amostras por bloco
ffmpeg -hide_banner -loglevel warning -y \
    -i "$1" \
    -ac 1 -ar 16000 \
    -c:a adpcm_ima_wav -block_size 256 \
    "$SAIDA"

echo ">> $SAIDA ($(du -h "$SAIDA" | cut -f1))"
echo "   agora rode: tools/build_data.sh && pio run -t uploadfs"
