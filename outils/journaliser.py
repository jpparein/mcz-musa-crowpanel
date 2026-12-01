"""Enregistre ce que la carte ecrit sur le port serie, avec l'heure devant chaque ligne,
dans journal.txt : c'est le format lu par analyse/dec.py.

Utilisation :   python outils/journaliser.py COM6
(fermez le moniteur serie de l'IDE Arduino avant : un seul programme peut tenir le port)
Arret : Ctrl+C.
"""
import sys, datetime, serial   # pip install pyserial

port = sys.argv[1] if len(sys.argv) > 1 else "COM6"
sortie = sys.argv[2] if len(sys.argv) > 2 else "journal.txt"
with serial.Serial(port, 115200, timeout=1) as s, open(sortie, "a", encoding="utf-8") as f:
    f.write("START " + datetime.datetime.now().strftime("%H:%M:%S") + "\n")
    print("Ecoute", port, "->", sortie, "(Ctrl+C pour arreter)")
    while True:
        try:
            ligne = s.readline().decode("utf-8", "replace").rstrip("\r\n")
        except KeyboardInterrupt:
            break
        if not ligne:
            continue
        h = datetime.datetime.now().strftime("%H:%M:%S.%f")[:-3]
        f.write(f"{h} {ligne}\n"); f.flush()
        print(ligne)
