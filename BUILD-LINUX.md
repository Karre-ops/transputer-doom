# DOOMHOST.EXE unter Linux bauen

Der Host laesst sich ohne Windows bauen: Open Watcom 2.0 fuer Linux kann
16-Bit-DOS-Programme erzeugen.

```
curl -L -o ow.tar.xz https://github.com/open-watcom/open-watcom-v2/releases/download/Current-build/ow-snapshot.tar.xz
mkdir -p /opt/watcom && tar -xJf ow.tar.xz -C /opt/watcom --strip-components=1
export WATCOM=/opt/watcom
export PATH=$WATCOM/binl64:$PATH
export INCLUDE="$WATCOM/h;$WATCOM/h/nt"
```

Die Quelldateien in HOST/ sind gross geschrieben, Linux unterscheidet das.
Deshalb in ein Arbeitsverzeichnis kopieren und klein schreiben:

```
mkdir build && cd HOST
for f in *; do cp "$f" "../build/$(echo "$f" | tr 'A-Z' 'a-z')"; done
cd ../build
wcl -ms -ox -k16384 -dMSDOS -dMSC -dBOARD_ID=1 -fe=doomhost.exe \
    iserver.c filec.c hostc.c serverc.c msdosc.c wlink.c doomvga.c
```

`-k16384` ist wichtig: Boot() legt 8 KB auf den Stapel, mit dem
Watcom-Standardstapel lief das Programm ueber. Ergebnis: DOOMHOST.EXE,
Rund 50 KB, Stapel 16 KB (im MZ-Kopf als SS:SP = xxxx:4000 zu sehen).
