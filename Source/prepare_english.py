"""Rebuild with python Source/prepare_english.py <folder containing cmudict.dict and LICENSE>.
Pinned source https://github.com/cmusphinx/cmudict/tree/74790861f652b15e4ac49015a90074ad62a27690
Only headwords are used. Ship the original license alongside the filtered list.
"""
import re, unicodedata, hashlib, sys
from pathlib import Path

def verified(name, digest):
    data = (folder / name).read_bytes()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"Unexpected version of {name}")
    return data

def telex(word):
    out, tone = "", ""
    for ch in unicodedata.normalize("NFD", word):
        if ch in "\u0301\u0300\u0309\u0303\u0323":
            tone = "sfrxj"["\u0301\u0300\u0309\u0303\u0323".index(ch)]
        elif ch in "\u0306\u031b":
            out += "w"
        elif ch == "\u0302":
            out += out[-1]
        else:
            out += "dd" if ch == "đ" else ch
    return out + tone

folder = Path(sys.argv[1])
source = verified("cmudict.dict", "81917843c7f44ce2b094ac63873c2c7a4cf802040792c455ba3ca406891c3d22")
license_text = verified("LICENSE", "bd4ce8e44170a5f9f481310ca85c51de3c4f851a65e679b40e603b143bd3542a")
tokens = (line.split()[0] for line in source.decode("utf-8").splitlines() if line.strip())
words = {w for w in tokens if re.fullmatch("[a-z]{3,32}", w)}
terms = set()
for name in ("vocabulary", "corrections", "phrases", "administration", "autocorrect", "context"):
    text = Path(f"Include/{name}.txt").read_text(encoding="utf-8-sig")
    terms.update(re.findall(r"[^\W\d_]+", text.lower()))
blocked = {telex(w): w for w in terms}
# Also protect shorthand spellings of ư, ươ and alternative uow/coda input.
for word in terms:
    key = telex(word)
    blocked[key.replace("uwow", "uow")] = word
    if key.startswith("uw"):
        blocked[key[1:]] = word

# Common borrowed terms and a small number of deliberate tie-breaks. Avoid
# promoting surnames at the expense of everyday syllables such as "bổ".
preferred = set("""now test how docs web website word file code new inbox review internet
    setup check copy comment free chat email online offline keyboard browser windows
    wordpress websocket javascript typescript username password dropdown backend frontend
    chrome excel powerpoint autocad microstation chatgpt github google outlook unicode
    download upload laptop smartphone wifi software developer server database desktop
    textbox toolbar screenshot clipboard localhost hyperlink bluetooth plugin login logout
    facebook youtube messenger""".split())
words = {w for w in words if w not in blocked and not w.startswith("ww")} | preferred
Path("Include/english.txt").write_bytes(("\n".join(sorted(words)) + "\n").encode("ascii"))
Path("Include/CMUdict-LICENSE.txt").write_bytes(license_text)
print(f"{len(words):,} distinct spellings")
