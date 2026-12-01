# Compresse les pages de interface_v2/web/ et les range dans interface_v2/page_web.h
# (elles sont envoyees telles quelles, compressees, par le serveur web de la carte).
# A relancer apres chaque modification d'une page, avant de compiler.
import gzip, pathlib

dossier = pathlib.Path(__file__).resolve().parents[1] / 'firmware' / 'interface_v2'
pages = [('PAGE_TELECOMMANDE', 'telecommande.html')]

lignes = ['// Genere par v2-crowpanel/outils/web_vers_h.py a partir de interface_v2/web/ : ne pas modifier a la main.',
          '#pragma once', '#include <stdint.h>', '']
for nom, fichier in pages:
    brut = (dossier / 'web' / fichier).read_bytes()
    z = gzip.compress(brut, compresslevel=9, mtime=0)
    lignes.append('// %s : %d octets, %d compresses' % (fichier, len(brut), len(z)))
    lignes.append('static const uint8_t %s[] = {' % nom)
    for i in range(0, len(z), 24):
        lignes.append('  ' + ','.join(str(b) for b in z[i:i + 24]) + ',')
    lignes.append('};')
    lignes.append('static const unsigned int %s_LEN = %d;' % (nom, len(z)))
    lignes.append('')
    print(fichier, len(brut), '->', len(z), 'octets')
(dossier / 'page_web.h').write_text('\n'.join(lignes), encoding='utf-8')
