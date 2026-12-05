#!/usr/bin/env python3
"""Quita del SARIF de CodeQL los resultados que caen solo en código de terceros o tests.

CodeQL para C/C++ con build manual no respeta `paths-ignore` (ve miniaudio.h y GLFW dentro de
build/); por eso se filtra acá antes de subir. Uso: filter_sarif.py <dir_con_sarif> [prefijos...]
"""
import glob
import json
import os
import sys

src = sys.argv[1]
ignore = tuple(sys.argv[2:]) or ("build/", "third_party/", "tests/")


def norm(uri):
    uri = uri.replace("file://", "")
    cwd = os.getcwd().rstrip("/") + "/"
    if uri.startswith(cwd):
        uri = uri[len(cwd):]
    while uri.startswith("./"):
        uri = uri[2:]
    return uri


for path in glob.glob(os.path.join(src, "*.sarif")):
    doc = json.load(open(path))
    kept = dropped = 0
    for run in doc.get("runs", []):
        out = []
        for r in run.get("results", []):
            uris = [norm(l["physicalLocation"]["artifactLocation"]["uri"])
                    for l in r.get("locations", []) if "physicalLocation" in l]
            if uris and all(u.startswith(ignore) for u in uris):
                dropped += 1
            else:
                out.append(r)
                kept += 1
        run["results"] = out
    json.dump(doc, open(path, "w"))
    print(f"{path}: {kept} resultados conservados, {dropped} descartados (terceros/tests)")
