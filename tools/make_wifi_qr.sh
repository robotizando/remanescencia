#!/usr/bin/env bash
#
# Gera o QR code de acesso a' rede da obra, para imprimir na plaquinha do
# pedestal (3dObjects/pedestal_plaquinha.scad).
#
# A camera nativa do Android e do iPhone reconhece o formato "WIFI:...;;" e
# oferece entrar na rede com um toque - ninguem precisa digitar a senha.
#
# SSID e senha saem do proprio src/app_config.h, entao o papel colado na
# plaquinha nunca diverge do firmware que esta' gravado na placa. Mudou a
# senha la'? Rode isto de novo e reimprima.
#
# Uso: tools/make_wifi_qr.sh
set -euo pipefail

RAIZ="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CONFIG="$RAIZ/src/app_config.h"
SAIDA_SVG="$RAIZ/docs/wifi-qr.svg"
SAIDA_PNG="$RAIZ/docs/wifi-qr.png"

if ! command -v qrencode >/dev/null 2>&1; then
    echo "erro: qrencode nao encontrado (apt install qrencode)" >&2
    exit 1
fi

# Pega o conteudo entre aspas de "#define <NOME> "..."" em app_config.h.
ler_define() {
    local nome="$1" valor
    valor="$(sed -n "s/^#define[[:space:]]\+$nome[[:space:]]\+\"\(.*\)\".*/\1/p" "$CONFIG")"
    if [ -z "$valor" ]; then
        echo "erro: $nome nao encontrado em $CONFIG" >&2
        exit 1
    fi
    printf '%s' "$valor"
}

# No formato de QR de Wi-Fi, \ ; , : e " sao separadores e precisam de barra
# invertida. Hoje nem o SSID nem a senha tem nenhum deles, mas uma senha nova
# com ";" geraria um QR que le' errado sem reclamar de nada.
escapar() {
    printf '%s' "$1" | sed 's/[\\;,:"]/\\&/g'
}

SSID="$(ler_define AP_SSID)"
SENHA="$(ler_define AP_PASSWORD)"

PAYLOAD="WIFI:T:WPA;S:$(escapar "$SSID");P:$(escapar "$SENHA");;"

mkdir -p "$(dirname "$SAIDA_SVG")"

# -l H   correcao de erro maxima: a plaquinha e' lida em pe', de longe, sob a
#        luz da galeria, e o papel ainda vai encardir ao longo da exposicao
# -m 4   margem minima que o padrao exige para o leitor achar o codigo
# -s     tamanho do modulo; no SVG e' so' escala, o vetor imprime em qualquer
#        tamanho, mas o PNG precisa de pixel suficiente para conferir na tela
qrencode -t SVG -l H -m 4 -o "$SAIDA_SVG" "$PAYLOAD"
qrencode -t PNG -l H -m 4 -s 12 -o "$SAIDA_PNG" "$PAYLOAD"

echo ">> rede '$SSID', senha '$SENHA'"
echo ">> $SAIDA_SVG (imprimir daqui)"
echo ">> $SAIDA_PNG (conferir na tela)"
echo "   teste com a camera de um Android E de um iPhone, no papel impresso."
