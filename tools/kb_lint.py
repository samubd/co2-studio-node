"""Lint della knowledge base kb/ del progetto co2-studio-node.

Controlla tutti i file .md sotto kb/:
- link relativi rotti (i link dentro codice inline o recintato vengono ignorati);
- link con maiuscole/minuscole diverse dal disco (Linux/GitHub è case-sensitive);
- pagine non linkate da kb/index.md (esclusi index, README, log e raw/);
- frontmatter YAML con i campi titolo, tag, fonti, aggiornato (AAAA-MM-GG) e stato;
- lunghezza massima di 150 righe (esclusi log.md e raw/).

Uso, dalla radice del repo:  python -P tools/kb_lint.py [--root PERCORSO]
Output: una riga per problema (TIPO  percorso[:riga]  dettaglio) e il riepilogo.
Exit code 0 se non ci sono errori, 1 altrimenti.
"""

import argparse
import datetime
import os
import re
import sys
from pathlib import Path
from urllib.parse import unquote

MAX_RIGHE = 150
CAMPI_FRONTMATTER = ("titolo", "tag", "fonti", "aggiornato", "stato")
STATI_AMMESSI = ("bozza", "verificato", "obsoleto")

# Pagine di servizio: non devono stare nell'indice.
PAGINE_SERVIZIO = {"index.md", "README.md", "log.md"}
# Pagine senza obbligo di frontmatter (oltre a raw/, che non si controlla).
SENZA_OBBLIGO_FRONTMATTER = PAGINE_SERVIZIO | {"domande-aperte.md"}

LINK_RE = re.compile(r"\[[^\]]*\]\(([^)\s]+)\)")
CODICE_INLINE_RE = re.compile(r"(`+).+?\1")
SCHEMA_RE = re.compile(r"^[A-Za-z][A-Za-z0-9+.-]*:")
CAMPO_RE = re.compile(r"^([A-Za-z_]+)\s*:")
DATA_RE = re.compile(r"^\d{4}-\d{2}-\d{2}$")


def link_nel_testo(testo):
    """Ritorna (numero_riga, target) per ogni link fuori da codice inline e recintato."""
    risultati = []
    in_recinto = False
    for num, riga in enumerate(testo.splitlines(), start=1):
        if riga.lstrip().startswith(("```", "~~~")):
            in_recinto = not in_recinto
            continue
        if in_recinto:
            continue
        pulita = CODICE_INLINE_RE.sub("", riga)
        for m in LINK_RE.finditer(pulita):
            risultati.append((num, m.group(1)))
    return risultati


def percorso_locale(target):
    """Ritorna il percorso del file linkato, o None se il link va ignorato."""
    if target.startswith("<") and target.endswith(">"):
        target = target[1:-1]
    # Ignora http:, https:, mailto: e simili, e i link solo-ancora (#...).
    if SCHEMA_RE.match(target) or target.startswith("#"):
        return None
    percorso = unquote(target.split("#", 1)[0])
    return percorso or None


def link_locali(file, testo):
    """Ritorna (riga, target, percorso_risolto, percorso_lessicale) per i link relativi di un file.

    Il percorso lessicale è solo normalizzato (senza resolve): su Windows resolve() restituisce
    la capitalizzazione reale del disco e nasconderebbe i link con maiuscole/minuscole errate.
    """
    risultati = []
    for num, target in link_nel_testo(testo):
        percorso = percorso_locale(target)
        if percorso is None:
            continue
        lessicale = Path(os.path.normpath(file.parent / percorso))
        risultati.append((num, target, lessicale.resolve(), lessicale))
    return risultati


def nome_su_disco_diverso(lessicale, root):
    """Ritorna (nome_nel_link, nome_reale) per il primo componente con maiuscole/minuscole errate.

    Ogni componente del percorso, dalla radice in giù, deve comparire esattamente in os.listdir()
    della cartella padre. Ritorna None se il percorso è corretto o non è sotto root.
    """
    try:
        parti = lessicale.relative_to(root).parts
    except ValueError:
        return None
    cartella = root
    for parte in parti:
        try:
            nomi = os.listdir(cartella)
        except OSError:
            return None
        if parte not in nomi:
            reale = next((n for n in nomi if n.lower() == parte.lower()), None)
            return (parte, reale) if reale else None
        cartella = cartella / parte
    return None


def ha_frontmatter(righe):
    """True se il file inizia con una riga '---'."""
    return bool(righe) and righe[0].strip() == "---"


def leggi_campi_frontmatter(righe):
    """Ritorna ({chiave: (riga, valore)}, errore_o_None) dal frontmatter."""
    campi = {}
    for indice in range(1, len(righe)):
        riga = righe[indice]
        if riga.strip() == "---":
            return campi, None
        m = CAMPO_RE.match(riga)
        if m:
            campi[m.group(1)] = (indice + 1, riga[m.end():].strip())
    return campi, "chiusura '---' del frontmatter mancante"


def data_valida(valore):
    """True se il valore è una data nel formato AAAA-MM-GG."""
    if not DATA_RE.match(valore):
        return False
    try:
        datetime.date.fromisoformat(valore)
    except ValueError:
        return False
    return True


def problemi_frontmatter(righe):
    """Ritorna la lista di (riga_o_None, dettaglio) per il frontmatter della pagina."""
    campi, errore_chiusura = leggi_campi_frontmatter(righe)
    problemi = []
    if errore_chiusura:
        problemi.append((None, errore_chiusura))
    for chiave in CAMPI_FRONTMATTER:
        if chiave not in campi:
            problemi.append((None, f"campo '{chiave}' mancante"))
    if "aggiornato" in campi:
        riga, valore = campi["aggiornato"]
        if not data_valida(valore):
            problemi.append((riga, f"'aggiornato' non è una data AAAA-MM-GG valida: '{valore}'"))
    if "stato" in campi:
        riga, valore = campi["stato"]
        if valore not in STATI_AMMESSI:
            problemi.append((riga, f"'stato' deve essere bozza, verificato o obsoleto: '{valore}'"))
    return problemi


def lint(root):
    """Esegue tutti i controlli e ritorna (numero_file, lista_errori)."""
    kb = root / "kb"
    pagine = sorted(kb.rglob("*.md"))
    errori = []

    # Destinazioni linkate da kb/index.md, risolte in percorsi assoluti.
    indice = kb / "index.md"
    linkate_da_indice = set()
    if indice.is_file():
        testo_indice = indice.read_text(encoding="utf-8-sig")
        linkate_da_indice = {dest for _, _, dest, _ in link_locali(indice, testo_indice)}

    for p in pagine:
        rel = p.relative_to(root).as_posix()
        rel_kb = p.relative_to(kb).as_posix()
        in_raw = rel_kb.startswith("raw/")
        testo = p.read_text(encoding="utf-8-sig")
        righe = testo.splitlines()

        # a. Link rotti e link con maiuscole/minuscole errate (tutti i file, raw/ compreso).
        for num, target, dest, lessicale in link_locali(p, testo):
            errata = nome_su_disco_diverso(lessicale, root)
            if errata:
                _, reale = errata
                errori.append(("LINK CASE", rel, num, f"-> {target} (su disco: {reale})"))
            elif not dest.exists():
                errori.append(("LINK ROTTO", rel, num, f"-> {target}"))

        # b. Pagine fuori indice.
        if not in_raw and rel_kb not in PAGINE_SERVIZIO and p.resolve() not in linkate_da_indice:
            errori.append(("FUORI INDICE", rel, None, "non linkata da kb/index.md"))

        # c. Frontmatter: se presente va validato; se assente serve solo dove è obbligatorio.
        if not in_raw:
            if ha_frontmatter(righe):
                for riga, dettaglio in problemi_frontmatter(righe):
                    errori.append(("FRONTMATTER", rel, riga, dettaglio))
            elif rel_kb not in SENZA_OBBLIGO_FRONTMATTER:
                errori.append(("FRONTMATTER", rel, None, "frontmatter assente"))

        # d. Lunghezza (esclusi log.md e raw/).
        if not in_raw and rel_kb != "log.md" and len(righe) > MAX_RIGHE:
            errori.append(("TROPPO LUNGA", rel, None, f"{len(righe)} righe (massimo {MAX_RIGHE})"))

    return len(pagine), errori


def main(argv=None):
    """Punto di ingresso: stampa i problemi e ritorna l'exit code."""
    if hasattr(sys.stdout, "reconfigure"):
        sys.stdout.reconfigure(encoding="utf-8")

    parser = argparse.ArgumentParser(description="Lint della knowledge base kb/.")
    parser.add_argument(
        "--root",
        type=Path,
        default=Path(__file__).resolve().parent.parent,
        help="radice del repo (default: cartella superiore a tools/)",
    )
    args = parser.parse_args(argv)
    root = args.root.resolve()

    if not (root / "kb").is_dir():
        print(f"ERRORE  {root / 'kb'}  cartella kb/ non trovata")
        return 1

    num_file, errori = lint(root)
    for tipo, rel, riga, dettaglio in errori:
        posizione = f"{rel}:{riga}" if riga else rel
        print(f"{tipo}  {posizione}  {dettaglio}")
    print(f"File: {num_file}  Errori: {len(errori)}")
    return 0 if not errori else 1


if __name__ == "__main__":
    sys.exit(main())
