"""Create the optional redistributable vocabulary from an English Wiktionary
Vietnamese JSONL extract (Kaikki.org). Run from project root.
See Include/NOTICE.txt for attribution, transformations and license.
"""
from pathlib import Path
import sys, re, gzip, json, unicodedata
src = Path(sys.argv[1])
out = Path('Include/vocabulary.txt')
valid = re.compile('[a-zàáảãạăằắẳẵặâầấẩẫậèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵđ]{1,9}')
skip = {'vulgar','offensive','derogatory','misspelling','obsolete','archaic','slur','obscene','nonstandard'}
words = set()
with (gzip.open if src.suffix == '.gz' else open)(src, 'rt', encoding='utf8') as f:
    for line in f:
        entry = json.loads(line)
        if entry['pos'] in {'name','character','romanization','symbol','prefix','suffix','combining_form'}:
            continue
        w = unicodedata.normalize('NFC',entry['word'])
        if not 1 <= len(w.split(' ')) <= 4 or not all(valid.fullmatch(t) for t in w.split(' ')):
            continue
        if any(skip.intersection(s.get('tags',())) for s in entry.get('senses',())):
            continue
        words.add(w)
out.write_text('\n'.join(sorted(words))+'\n',encoding='utf8',newline='\n')
print(len(words),'entries',len({s for w in words for s in w.split()}),'syllables')
