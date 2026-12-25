#!/usr/bin/python3
"""Keeps the catalogs in src/i18n in step with the sources.

  scripts/i18n-sync.py          rewrite en.json, drop what the others no longer need
  scripts/i18n-sync.py --check  change nothing, exit 1 if something is off (a test runs this)

en.json holds every text the app shows: what the code passes to qsTr(),
tr() and translate(), and the element and scene names. A catalog may lack a text, which then
shows in English, except for the languages in COMPLETE.
"""
import json
import pathlib
import re
import sys

COMPLETE = {"cs", "nl"}
root = pathlib.Path(__file__).resolve().parent.parent
folder = root / "src" / "i18n"
check = "--check" in sys.argv


def read(code):
    return json.loads((folder / f"{code}.json").read_text(encoding="utf-8"))


def placeholders(text):
    return sorted(re.findall(r"%L?(?:\d+|n)", text))


old = read("en")
english = {}
sources = [path for kind in ("*.qml", "*.cpp", "*.h") for path in sorted((root / "src").glob(kind))]
for path in sources:
    code = re.sub(r"^\s*//.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    for text, counted in re.findall(r'\b(?:qsTr\(|tr\(|translate\(\s*"\w+",)\s*"((?:[^"\\]|\\.)*)"\s*(,)?', code):
        text = json.loads(f'"{text}"')
        # A counted text needs its English singular, which is written by hand.
        english[text] = old.get(text, {"one": text, "other": text}) if counted else text
for line in (root / "data" / "elements.txt").read_text(encoding="utf-8").splitlines():
    if "|" in line and not line.startswith("# "):
        name = line.split(":", 1)[1].split("|")[0].strip()
        english[name] = name
english = dict(sorted(english.items(), key=lambda item: (item[0].lower(), item[0])))

problems = []
if check and old != english:
    differ = [text for text in {**old, **english} if old.get(text) != english.get(text)]
    problems.append("en.json is out of date, run scripts/i18n-sync.py: " + ", ".join(differ))


def write(code, catalog):
    (folder / f"{code}.json").write_text(json.dumps(catalog, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if not check:
    write("en", english)
for path in sorted(folder.glob("*.json")):
    code = path.stem
    if code == "en":
        continue
    catalog = read(code)
    if not check:
        catalog = {text: catalog[text] for text in english if text in catalog}
        write(code, catalog)
    missing = [text for text in english if text not in catalog]
    print(f"{code}: {len(english) - len(missing)} of {len(english)}")
    if missing and code in COMPLETE:
        problems += [f"{code} lacks: {text}" for text in missing]
    for text, translation in catalog.items():
        forms = translation if isinstance(translation, dict) else {"other": translation}
        if text not in english:
            problems.append(f"{code} translates what the app never says: {text}")
        elif isinstance(english[text], dict) != isinstance(translation, dict) or not forms.get("other"):
            problems.append(f"{code} has the wrong forms for: {text}")
        elif placeholders(forms["other"]) != placeholders(text):
            problems.append(f"{code} has other placeholders in: {text}")
print("\n".join(problems))
sys.exit(1 if problems else 0)
