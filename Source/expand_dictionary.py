"""Rebuild the 5,000 Space rules offline from S-Keys and the licensed
Kaikki extract used by prepare_dictionary.py. No example text is exported.
Run from project root. Only the first 1048 original rules are input.
"""
from collections import Counter, defaultdict
from pathlib import Path
from unicodedata import normalize
import gzip
import json
import re
import hashlib

root = Path("Include")
def read(name):
    return (root / (name + ".txt")).read_text(encoding="utf-8-sig").splitlines()

def save(name, lines):
    Path(name).write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")

def windows(words):
    return (" ".join(p) for p in zip(words, words[1:]))

archive = Path("tmp/vi.jsonl.gz")
assert hashlib.sha256(archive.read_bytes()).hexdigest() == "6adcb83f6a00e17ee2f3f658f7da61e38fd90ceabaa8a5f9bd4d2500cc40d309"
old = read("corrections")[:1048]
rules = dict(line.split("=") for line in old)
legacy = Path("docs/tu-sua-1000.md").read_text(encoding="utf8")
approved = {m[1] for m in re.finditer(r"^\| \d+ \| (.+?) \| .+? \|$",legacy,re.M)}
auto = [k for k in rules if k in approved]
assert len(rules) == 1048 and len(set(auto)) == 1000 and set(auto) <= rules.keys()
vocab = set(read("vocabulary"))
priority = Counter()
for line in read("phrases") + read("administration"):
    priority.update(windows(line.lower().split()))
good = {pair for phrase in vocab for pair in windows(phrase.split())} | priority.keys() | set(rules.values())
observed, counts = Counter(), Counter()
with gzip.open(archive, "rt", encoding="utf8") as f:
    for line in f:
        entry = json.loads(line)
        for sense in entry.get("senses", []):
            for example in sense.get("examples", []):
                for part in re.split(r"[^\w ]+", normalize("NFC",example.get("text","")).lower()):
                    words = part.split()
                    counts.update(words)
                    observed.update(windows(words))
valid = {word for phrase in vocab for word in phrase.split()} | counts.keys()
# Replace untypeable double accents and obsolete combinations intercepted
# by the single word "nghành". The originals stay available for review.
auto = [key for key in auto if key not in {"báo cáọ","trò chuyẹn","câu chuyẹn"}
        and not key.startswith("nghành ")]
manual = """
báo cạo=báo cáo
trò chuỵen=trò chuyện
câu chuỵen=câu chuyện
sử lý=xử lý
xữ dụng=sử dụng
bỗ xung=bổ sung
chân trọng=trân trọng
trỉnh sửa=chỉnh sửa
chỉnh sủa=chỉnh sửa
kiễm tra=kiểm tra
kiễm soát=kiểm soát
kỷ năng=kỹ năng
kỷ thuật=kỹ thuật
kỹ niệm=kỷ niệm
sử lí=xử lí
trãi nghiệm=trải nghiệm
trãi qua=trải qua
nghĩ phép=nghỉ phép
nghĩ hưu=nghỉ hưu
nghĩ lễ=nghỉ lễ
xuất xắc=xuất sắc
nhầm lẩn=nhầm lẫn
sẵn sàn=sẵn sàng
nổ lực=nỗ lực
đặt biệt=đặc biệt
đặt điểm=đặc điểm
khắc khe=khắt khe
cọ sát=cọ xát
sáng lạng=xán lạn
sát nhập=sáp nhập
lãng mạng=lãng mạn
dành giật=giành giật
giành dụm=dành dụm
bắt trước=bắt chước
sửa chửa=sửa chữa
dữ dìn=giữ gìn
bền vửng=bền vững
đễ dàng=dễ dàng
vui vẽ=vui vẻ
mạnh mẻ=mạnh mẽ
rõ ràn=rõ ràng
rỏ ràng=rõ ràng
thắc mắt=thắc mắc
trắc chắn=chắc chắn
nói truyện=nói chuyện
vô hình chung=vô hình trung
diển ra=diễn ra
chuyên ngàng=chuyên ngành
hướng dẩn=hướng dẫn
giải quyêt=giải quyết
nhắc nhỡ=nhắc nhở
cở sở=cơ sở
địa chĩ=địa chỉ
văn bãn=văn bản
báo cào=báo cáo
quy địng=quy định
pháp luât=pháp luật
chính xát=chính xác
phản hòi=phản hồi
khuyến mải=khuyến mãi
tài khoãn=tài khoản
bãn đồ=bản đồ
bãn sao=bản sao
bãn chính=bản chính
điều chĩnh=điều chỉnh
đề suât=đề xuất
hồ xơ=hồ sơ
sở hửu=sở hữu
dự thão=dự thảo
xác nhậnn=xác nhận
"""
for line in manual.strip().splitlines():
    bad,target = line.split("=")
    if bad not in rules and bad not in good and bad not in observed and bad != target:
        auto.append(bad)
        rules[bad]=target
# Only an unknown spelling of ONE syllable can be added automatically.
# Known homophones and ambiguous phrases need explicit human curation.
tones = "ảẳẩẻểỉỏổởủửỷãẵẫẽễĩõỗỡũữỹ"
confuse = str.maketrans(tones,tones[12:] + tones[:12])
initials = ["tr ch", "s x", "gi d r", "l n", "v d", "ng ngh", "g gh"]
finals = ["n ng", "t c", "nh n"]
def others(word, groups, head):
    for row in groups:
        variants = row.split()
        src = next((x for x in sorted(variants,key=len,reverse=True)
                    if (word.startswith(x) if head else word.endswith(x))),None)
        if not src:
            continue
        if head and word.startswith(("ng","nh","gi","gh")) and len(src)==1:
            continue
        if head and src in ("gh","ngh","g","ng") and not re.match("[ie]",normalize("NFD",word[len(src):])):
            continue
        if not head:
            rime = normalize("NFC",re.sub("[\u0300\u0301\u0303\u0309\u0323]","",normalize("NFD",word[:-len(src)])))
            if not rime or rime[-1]=="y" or (rime[-1] in "ơê" and not rime.endswith(("ươ","iê","yê"))):
                continue
            use_nh = rime[-1] in "iê" and not rime.endswith(("iê","yê"))
            if (row=="nh n") != use_nh or (src=="n" and rime.endswith("â")):
                continue
        for dst in variants:
            if head and dst=="gi" and normalize("NFD",word[len(src):]).startswith("i"):
                continue
            if dst != src:
                yield dst+word[len(src):] if head else word[:-len(src)]+dst

def misspellings(word):
    if word.translate(confuse) != word:
        yield word.translate(confuse), 12, "hỏi/ngã"
    for w in others(word, initials, True):
        yield w, 11 if w[:1] in "sxct" else 9, "âm đầu"
    for w in others(word, finals, False):
        yield w, 7, "âm cuối"
    bare = normalize("NFC",re.sub("[\u0300\u0301\u0303\u0309\u0323]","",normalize("NFD",word)))
    if bare != word:
        yield bare, 5, "thiếu dấu thanh"
    for mark in ("\u0302","\u0306","\u031b"):
        plain = normalize("NFC",normalize("NFD",word).replace(mark,""))
        if plain != word:
            yield plain, 7, "thiếu dấu nguyên âm"
    if word.startswith("đ"):
        yield "d"+word[1:], 7, "đ/d"

pool = defaultdict(list)
for target in sorted(good):
    if len(target.split()) != 2 or target in rules or "thuở" in target:
        continue
    words = target.split()
    seen = observed[target]
    if target not in vocab and not (seen and target in priority):
        continue
    common = min(counts[w] for w in words)
    if not common and not seen and not priority[target]:
        continue
    for i, correct in enumerate(words):
        if len(correct)<2 or words[1]=="dục" and words[0] in {"tình","sinh"}:
            continue
        for wrong, score, kind in misspellings(correct):
            if wrong in valid or len(wrong)<2 or wrong in {"nghành","nghiệpp","yueej"}:
                continue
            bad = " ".join(words[:i]+[wrong]+words[i+1:])
            if bad in good or bad in observed or bad in rules:
                continue
            if re.search(r"[fwz]|corona|virus|doạ|o[àáảãạèéẻẽẹ]|u[ỷỳýỵỹ]|u[ởỡỏ]|uy[èẻéẹẽ]|u[éẹ]",bad):
                continue
            quality = (min(6,seen)*6 + min(20,common) + min(2,priority[target])*18 + score)
            pool[bad].append((quality,target,kind))
eligible=sorted([(items[0][0],bad,items[0][1],items[0][2]) for bad,items in pool.items()
                 if len({t for _,t,_ in items})==1],key=lambda x:(-x[0],x[1]))
print("eligible", len(eligible),"targets",len({e[2] for e in eligible}))
usage = Counter(rules[key] for key in auto)
kinds = Counter()
for cap,min_score in ((1,38),(2,36),(2,0)):
    for score, bad, target, kind in eligible:
        if len(auto)==5000:
            break
        if score < min_score or usage[target]>=cap or bad in rules:
            continue
        auto.append(bad)
        rules[bad]=target
        usage[target]+=1
        kinds[kind]+=1
    if len(auto)==5000:
        break
print(len(auto),"pairs",len(usage),"targets",kinds, "final score",score)
assert len(auto)==5000 and len(set(auto))==5000
save("Include/autocorrect.txt",auto)
save("Include/corrections.txt",(k+"="+v for k,v in rules.items()))
save("docs/tu-sua-5000.md",["# 5.000 cặp tự sửa của S-Keys", "",
    "Nhấn Space để sửa và nhấn Backspace ngay sau đó để khôi phục. Có thể nhấn Esc trước Space để giữ nguyên.",
    "", "Các mục được xếp theo chữ cái, không theo tần suất lỗi. Xem nguồn và giấy phép trong [NOTICE](../Include/NOTICE.txt).",
    "","| STT | Gõ | Tự sửa |","|---:|---|---|"]+
    [f"| {i} | {k} | {rules[k]} |" for i,k in enumerate(sorted(auto),1)])
