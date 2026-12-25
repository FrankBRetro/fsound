; SpIDE form
form insert "Put in a sound" dialog 280 136 modal
label l1 16 16 72 16 "What:"
combo what 96 16 168 16 "Silence\nSine wave\nSquare wave\nSaw wave\nNoise"
label l2 16 40 72 16 "Hertz:"
spin hz 96 40 96 16 "20 20000 20"
label l3 16 64 72 16 "Length:"
spin ms 96 64 96 16 "10 60000 100"
label l4 200 64 64 16 "ms"
button ok 32 104 96 16 "OK" default close
button cancel 144 104 96 16 "Cancel" cancel
