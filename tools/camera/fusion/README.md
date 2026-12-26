# Rafale fusionnée : essai hors de plasma-camera

`rafale.cpp` fait un aperçu, prend une rafale en pleine résolution et écrit deux images brutes (BGRX) :
une seule image (`-1.raw`) et la fusion (`-n.raw`). Le moteur (`fusion.cpp`, `fusion.h`) est dans le patch
`pkgbuilds/plasma-camera-diting/0005-…`, dossier `src/plasmacamera/`.

    g++ -std=c++20 -O3 -mcpu=native rafale.cpp fusion.cpp -o rafale $(pkg-config --cflags --libs libcamera) -pthread
    ./rafale /base/soc@0/cci@ac15000/i2c-bus@0/camera@10 /tmp/frontale 15
    ffmpeg -f rawvideo -pix_fmt bgr0 -s 2584x1952 -i /tmp/frontale-n.raw frontale.png
