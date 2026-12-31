#!/usr/bin/env python3
"""Rebuilds data/accents.tsv: python3 tools/make-accents.py > data/accents.tsv

Columns: symbol, group, name, more words to search, plain letters it is found under.
Within a letter the most used come first, because Enter takes the first one.
"""
import unicodedata

LETTERS = {
    "a": "áàâäãåāæąăªα", "b": "ßβ", "c": "çćčċĉ©¢", "d": "ďđðδ°", "e": "éèêëēęěėə€", "f": "ƒ",
    "g": "ğģġĝγ", "h": "ħĥ", "i": "íìîïīįıi̇¡".replace("i̇", ""), "j": "ĵ", "k": "ķ", "l": "łľļĺ£λ",
    "m": "µ", "n": "ñńňņŋ", "o": "óòôöõøōőœº°ω", "p": "þπ¶£", "q": "¿", "r": "řŕ®", "s": "ßśšşșŝ§$σ",
    "t": "ťţțþ™", "u": "úùûüūůűųŭ", "v": "", "w": "ŵẃẁẅ", "x": "×", "y": "ýÿŷ¥", "z": "žźż",
}
# Group number, then symbols. Letters are group 0.
SYMBOLS = {
    1: "“”‘’«»‹›„‚–—…•·¿¡§¶†‡°′″©®™№ªº",
    2: "€£¥¢$₹₽₩₿₺₪₫₱₴",
    3: "±×÷≈≠≤≥∞√∑∏∂∫∆µπ‰¬∈∉∩∪⊂∅¼½¾⅓⅔⅛¹²³⁴ⁿ₀₁₂₃",
    4: "←→↑↓↔↕↗↘↙↖⇐⇒⇔↩↪⏎✓✗★☆■□▲▼◆○●",
    5: "αβγδεζηθικλμνξοπρστυφχψωΓΔΘΛΞΠΣΦΨΩ",
}
# What people call them, where Unicode's name would not be typed.
WORDS = {
    "“": "quote open curly", "”": "quote close curly", "‘": "quote open curly", "’": "quote apostrophe curly",
    "«": "quote french guillemet", "»": "quote french guillemet", "…": "dots ellipsis", "•": "dot", "·": "middle dot",
    "©": "c", "®": "r", "™": "tm trademark", "¿": "spanish", "¡": "spanish", "§": "law paragraph", "¶": "paragraph",
    "°": "temperature", "£": "gbp british", "€": "eur", "¥": "jpy japanese yuan", "$": "usd", "₿": "btc", "₹": "inr indian",
    "×": "times multiply", "÷": "divide", "≈": "approximately about", "≠": "not equal unequal", "≤": "less equal",
    "≥": "greater equal more", "√": "root", "∑": "sum", "µ": "micro mu", "½": "half", "¼": "quarter", "¾": "quarters",
    "²": "squared power", "³": "cubed power", "✓": "tick yes", "✗": "cross no", "⏎": "enter return", "ß": "eszett german ss",
    "ñ": "enye spanish", "ç": "cedilla french", "æ": "ash ae", "œ": "oe", "ø": "slash", "å": "ring", "ü": "umlaut", "ö": "umlaut",
    "ä": "umlaut",
}


def name(symbol):
    text = unicodedata.name(symbol).lower()
    for old, new in {"latin small letter ": "", "latin capital letter ": "capital ", "latin small ligature ": "",
                     "latin capital ligature ": "capital ", "greek small letter ": "greek ",
                     "greek capital letter ": "greek capital ", "vulgar fraction ": "", " sign": "", "-pointing": ""}.items():
        text = text.replace(old, new)
    return text


rows = {}  # symbol -> [group, letters]
for letter, symbols in LETTERS.items():
    for symbol in symbols:
        upper = {"ß": "ẞ"}.get(symbol, symbol.upper())
        accent = unicodedata.name(symbol).startswith("LATIN") and symbol != "ª"
        if not accent or len(upper) != 1 or upper == symbol:
            upper = symbol  # € is found under both e and E
        group = 0 if accent else next(g for g, all_ in SYMBOLS.items() if symbol in all_)
        rows.setdefault(symbol, [group, []])[1].append(letter)
        rows.setdefault(upper, [group, []])[1].append(letter.upper())
for group, symbols in SYMBOLS.items():
    for symbol in symbols:
        rows.setdefault(symbol, [group, []])

for symbol, (group, letters) in sorted(rows.items(), key=lambda row: row[1][0]):
    lower = symbol.lower() if symbol != "ẞ" else "ß"
    print(symbol, group, name(symbol), WORDS.get(symbol, WORDS.get(lower, "")), " ".join(letters), sep="\t")
