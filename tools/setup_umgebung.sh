#!/usr/bin/env bash
# Richtet die komplette Arbeitsumgebung ein (Linux). Mehrfach ausfuehrbar.
# vitasdk.org ist in Claudes Umgebung gesperrt; die signierten Kanal-Dateien liegen
# aber auch im offiziellen Repo vitasdk/vitasdk.github.io. vdpm prueft die Signaturen weiterhin.
set -euo pipefail
export VITASDK=${VITASDK:-/usr/local/vitasdk}
EXT=${EXT:-$HOME/z-extern}
mkdir -p "$EXT"
[ -d "$EXT/vdpm" ] || git clone -q --depth 1 https://github.com/vitasdk/vdpm "$EXT/vdpm"
[ -d "$EXT/vitasdk.github.io" ] || git clone -q --depth 1 https://github.com/vitasdk/vitasdk.github.io "$EXT/vitasdk.github.io"
export VITASDK_CHANNEL_BASE_URL="file://$EXT/vitasdk.github.io/channels"
[ -x "$VITASDK/bin/arm-vita-eabi-gcc" ] || "$EXT/vdpm/bootstrap-vitasdk.sh" --install-dir "$VITASDK"
export PATH="$VITASDK/bin:$PATH"
# Ohne VDPM_NONINTERACTIVE wartet pacman endlos auf eine Y/n-Antwort.
VDPM_NONINTERACTIVE=1 vdpm install vitaGL vitaShaRK libmathneon sdl2 sdl2_mixer \
    libvorbis libogg libpng zlib taihen kubridge </dev/null
python3 -m pip install -q --break-system-packages capstone pefile unicorn
arm-vita-eabi-gcc --version | head -1
echo "Fertig. In jeder Shell: export VITASDK=$VITASDK PATH=$VITASDK/bin:\$PATH"
