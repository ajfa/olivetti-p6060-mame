#!/bin/bash
# Downloads the P6060 technical manuals from z80ne.com into manuals/
set -u
dest="${P6060_MANUALS:-$(dirname "$0")/../manuals}"
mkdir -p "$dest"
base=https://www.z80ne.com/p6060/manuali
while read -r path; do
  name=$(basename "$path" | sed 's/%20/ /g')
  [ -s "$dest/$name" ] && continue
  curl -sS -f -o "$dest/$name" "$base/$path" && echo "ok $name" || echo "FAIL $path"
done <<'EOF'
stac/manuale%20stac%20vol1-1.pdf
stac/manuale%20stac%20vol1-2.pdf
stac/manuale%20stac%20vol1-3.pdf
stac/manuale%20stac%20vol2.pdf
stac/stac-2.pdf
stac/stac-3.pdf
stac/stac-4.pdf
stac/note%20varie.pdf
stac/video%2015.pdf
stac/ra008.pdf
stac/goino.pdf
stac/convertire%20P6060%20in%20P6066.pdf
System/P6060/P6060%20i_o%20con%20perif%20esterne%20-%20man%20prog.pdf
System/P6060/P6060%20Manuale%20Generale%20del%20sistema.pdf
System/P6060/P6060%20prestazioni%20grafiche.pdf
System/P6060/P6060%20Assembler%20-%20manuale%20generale.pdf
System/P6066/P6066%20i_o%20fisico%20in%20%20assembler.pdf
System/system%20configuration/system%20configuration.pdf
System/system%20configuration/guida%20alla%20configurazione.pdf
fdu/fdu.pdf
fdu/fdu4.pdf
fdu/flodis.pdf
configurazioni%20nel%20tempo.pdf
EOF
