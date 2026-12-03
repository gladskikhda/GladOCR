#!/usr/bin/env python3
"""Cut the table crops of the corpus pages.

The boxes are written by hand in boxes.json — the corpus pages are degraded
scans, and a rule detector reads them differently every time. The boxes were
picked from the ruling lines of each table and are checked by eye.

    python3 crops.py            # cut the crops and write tables.json
"""
import json
import pathlib

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
CORPUS = REPO / "tests" / "fixtures" / "orientation-corpus"
BOXES = HERE / "boxes.json"
CELLS = HERE / "cells.json"
SET = HERE / "tables.json"
CROPS = HERE / "work" / "crops"

NAMES = {
    "6_6_eq_table_easy.png": "thermo-functions",
    "7_7_eq_table_hard.png": "phase-equilibrium",
    "8_8_eq_table_insane.png": "boundary-layers",
    "9_9_tables.png": ["thermodynamic-values", "indices", "dimensionless-numbers",
                       "reaction-values", "physical-constants"],
}


def main():
    boxes = json.loads(BOXES.read_text())
    cells = json.loads(CELLS.read_text()) if CELLS.is_file() else {}
    CROPS.mkdir(parents=True, exist_ok=True)

    tables = []
    for page, page_boxes in boxes.items():
        image = Image.open(CORPUS / page)
        width, height = image.size
        names = NAMES[page]
        names = names if isinstance(names, list) else [names]
        for index, box in enumerate(page_boxes):
            name = names[index]
            crop_path = CROPS / f"{name}.png"
            image.crop(tuple(box)).save(crop_path)
            tables.append({
                "id": name,
                "page": page,
                "pixels": box,
                "box": [round(box[0] / width * 1000), round(box[1] / height * 1000),
                        round(box[2] / width * 1000), round(box[3] / height * 1000)],
                "crop": f"work/crops/{name}.png",
                "cells": cells.get(name, []),
            })
            print(name, page, box, "->", crop_path)

    SET.write_text(json.dumps({"tables": tables}, ensure_ascii=False, indent=2))
    print("written to", SET)


if __name__ == "__main__":
    main()
