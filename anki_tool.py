"""The Python side of the flashcard updater.

Handles .apkg files, PDFs and the Anki collection. Every decision about cards
is made by the C++ program, which passes all file paths as arguments.

A record is a tuple (type, values), where values is a list of (name, text)
pairs. The order of the values matters and names may repeat.
"""

import argparse
import contextlib
import hashlib
import json
import os
import re
import shutil
import sqlite3
import sys
import tempfile
import warnings
import zipfile

# genanki, pymupdf and anki are imported inside the commands that use them, so a
# missing package only stops the command that needs it.

FORMAT_LINE = b"FCX 1"
RENDER_DPI = 200
PICTURE_PATTERN = re.compile(
    r"""<img\b[^>]*?\bsrc\s*=\s*["']?(flashcard-[^"'\s<>/\\]+)""", re.IGNORECASE)


class ToolError(Exception):
    """A failure with a message that can be shown to the user as it is."""


# ---------------------------------------------------------------------------
# Shared text format
# ---------------------------------------------------------------------------

def read_records(path):
    with open(path, "rb") as file:
        data = file.read()
    position = 0

    def damaged():
        return ToolError(f"Damaged record file: {path} (byte {position}).")

    def read_line():
        nonlocal position
        end = data.find(b"\n", position)
        if end < 0:
            raise damaged()
        line = data[position:end]
        position = end + 1
        return line

    def decode(raw):
        try:
            return raw.decode("utf-8")
        except UnicodeDecodeError:
            raise damaged() from None

    if read_line() != FORMAT_LINE:
        raise ToolError(f"Not an FCX 1 file: {path}")

    records = []
    while position < len(data):
        word, _, count = read_line().partition(b" ")
        if word != b"record" or not count.isdigit():
            raise damaged()
        record_type = decode(read_line())
        if not record_type:
            raise damaged()

        values = []
        for _ in range(int(count)):
            name, _, length = read_line().rpartition(b" ")
            if not name or not length.isdigit():
                raise damaged()
            end = position + int(length)
            if data[end:end + 1] != b"\n":
                raise damaged()
            values.append((decode(name), decode(data[position:end])))
            position = end + 1
        records.append((record_type, values))
    return records


def write_records(path, records):
    chunks = [FORMAT_LINE, b"\n"]
    for record_type, values in records:
        chunks.append(f"record {len(values)}\n{record_type}\n".encode("utf-8"))
        for name, text in values:
            raw = text.encode("utf-8")
            chunks.append(f"{name} {len(raw)}\n".encode("utf-8"))
            chunks.append(raw)
            chunks.append(b"\n")

    with temporary_file(path) as temporary:
        with open(temporary, "wb") as file:
            file.write(b"".join(chunks))


@contextlib.contextmanager
def temporary_file(path):
    """Give a temporary path beside `path`, renamed to `path` on success."""
    folder = os.path.dirname(os.path.abspath(path))
    handle, temporary = tempfile.mkstemp(dir=folder, suffix=".tmp")
    os.close(handle)
    try:
        yield temporary
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.remove(temporary)


def value_of(values, name):
    for value_name, text in values:
        if value_name == name:
            return text
    raise ToolError(f"A record has no '{name}' value.")


def values_of(values, name):
    return [text for value_name, text in values if value_name == name]


def records_of(records, record_type):
    return [values for found_type, values in records if found_type == record_type]


# ---------------------------------------------------------------------------
# read: exported deck -> deck file
# ---------------------------------------------------------------------------

def cmd_read(apkg, deckname, out):
    unsupported = ("Unsupported deck. Re-export it with support for older Anki "
                   "versions.")
    if not os.path.isfile(apkg):
        raise ToolError("Cannot open the .apkg file.")
    if not zipfile.is_zipfile(apkg):
        raise ToolError(unsupported)

    with zipfile.ZipFile(apkg) as archive, tempfile.TemporaryDirectory() as folder:
        names = archive.namelist()
        if "collection.anki21" in names:
            database = "collection.anki21"
        elif "collection.anki21b" in names:
            # collection.anki2 is only a placeholder in this kind of export
            raise ToolError(unsupported)
        elif "collection.anki2" in names:
            database = "collection.anki2"
        else:
            raise ToolError(unsupported)

        extracted = archive.extract(database, folder)
        with contextlib.closing(sqlite3.connect(extracted)) as connection:
            records = read_deck(connection, deckname)

    write_records(out, records)


def read_deck(connection, deckname):
    decks_json, models_json = connection.execute(
        "SELECT decks, models FROM col").fetchone()
    decks = json.loads(decks_json)
    models = json.loads(models_json)

    deck = next((d for d in decks.values() if d["name"] == deckname), None)
    if deck is None:
        found = ", ".join(sorted(d["name"] for d in decks.values()))
        raise ToolError(f"Deck not found. Decks in this file: {found}")
    deck_id = int(deck["id"])

    # odid is the home deck of a card that is in a filtered deck
    rows = connection.execute(
        "SELECT id, guid, mid, tags, flds FROM notes WHERE id IN "
        "(SELECT nid FROM cards WHERE did = ? OR odid = ?) ORDER BY id",
        (deck_id, deck_id)).fetchall()
    if not rows:
        raise ToolError("The deck is empty.")

    records = [("deck", [("id", str(deck_id)), ("name", deck["name"])])]

    for model_id in sorted({row[2] for row in rows}):
        model = models[str(model_id)]
        values = [("id", str(model_id)), ("name", model["name"])]
        for field in sorted(model["flds"], key=lambda f: f["ord"]):
            values.append(("field", field["name"]))
        values.append(("css", model["css"]))
        for template in sorted(model["tmpls"], key=lambda t: t["ord"]):
            values.append(("template", template["name"]))
            values.append(("question", template["qfmt"]))
            values.append(("answer", template["afmt"]))
        records.append(("notetype", values))

    for note_id, guid, model_id, tags, fields in rows:
        values = [("guid", guid), ("noteid", str(note_id)),
                  ("notetype", str(model_id)), ("tags", " ".join(tags.split()))]
        values.extend(("field", field) for field in fields.split("\x1f"))
        records.append(("note", values))

    return records


# ---------------------------------------------------------------------------
# guids: deck names and fronts -> GUIDs
# ---------------------------------------------------------------------------

def cmd_guids(input_path, out):
    import genanki

    guids = []
    for values in records_of(read_records(input_path), "front"):
        text = " ".join(value_of(values, "front").split())
        guid = genanki.guid_for(value_of(values, "deck"), text)
        guids.append(("guid", [("key", value_of(values, "key")), ("guid", guid)]))
    write_records(out, guids)


# ---------------------------------------------------------------------------
# render: PDF -> one PNG per page and pages.txt
# ---------------------------------------------------------------------------

def cmd_render(pdffile, folder):
    import pymupdf

    pymupdf.TOOLS.mupdf_display_errors(False)
    folder = os.path.abspath(folder)

    # The old folder is deleted, so make sure it is one that render made.
    if os.path.exists(folder):
        if not os.path.isdir(folder) or (
                os.listdir(folder)
                and not os.path.isfile(os.path.join(folder, "pages.txt"))):
            raise ToolError(f"Not replacing {folder}: it is not a picture folder.")

    try:
        document = pymupdf.open(pdffile)
    except Exception as error:
        raise ToolError(f"Cannot render the PDF. {error}") from None

    with document:
        if not document.is_pdf or document.needs_pass or document.page_count == 0:
            raise ToolError("Cannot render the PDF.")

        temporary = tempfile.mkdtemp(dir=os.path.dirname(folder))
        try:
            pages = []
            for number, page in enumerate(document, start=1):
                png = page.get_pixmap(dpi=RENDER_DPI).tobytes("png")
                name = f"flashcard-{hashlib.sha1(png).hexdigest()[:12]}.png"
                with open(os.path.join(temporary, name), "wb") as file:
                    file.write(png)
                pages.append(("page", [("number", str(number)), ("file", name)]))
            write_records(os.path.join(temporary, "pages.txt"), pages)

            if os.path.exists(folder):
                shutil.rmtree(folder)
            os.rename(temporary, folder)
        finally:
            if os.path.exists(temporary):
                shutil.rmtree(temporary)


# ---------------------------------------------------------------------------
# write: changed notes and pictures -> update .apkg
# ---------------------------------------------------------------------------

def make_model(values):
    import genanki

    templates = [
        {"name": name, "qfmt": question, "afmt": answer}
        for name, question, answer in zip(values_of(values, "template"),
                                          values_of(values, "question"),
                                          values_of(values, "answer"))
    ]
    return genanki.Model(
        int(value_of(values, "id")),
        value_of(values, "name"),
        fields=[{"name": name} for name in values_of(values, "field")],
        templates=templates,
        css=value_of(values, "css"))


def cmd_write(changes, mediafolder, out):
    import genanki

    records = read_records(changes)
    if not os.path.isdir(mediafolder):
        raise ToolError(f"No picture folder: {mediafolder}")

    models = {value_of(values, "id"): make_model(values)
              for values in records_of(records, "notetype")}

    deck_records = records_of(records, "deck")
    if len(deck_records) != 1:
        raise ToolError("The changes file must hold one deck record.")
    deck = genanki.Deck(int(value_of(deck_records[0], "id")),
                        value_of(deck_records[0], "name"))

    media = set()
    for values in records_of(records, "note"):
        guid = value_of(values, "guid")
        model = models.get(value_of(values, "notetype"))
        if model is None:
            raise ToolError(f"Note {guid} has an unknown note type.")
        fields = values_of(values, "field")
        if len(fields) != len(model.fields):
            raise ToolError(f"Note {guid} has {len(fields)} fields, but its note "
                            f"type has {len(model.fields)}.")

        for field in fields:
            for name in PICTURE_PATTERN.findall(field):
                path = os.path.join(mediafolder, name)
                # if it is not there, it belongs to a tag-only change and is
                # already in Anki
                if os.path.isfile(path):
                    media.add(path)

        position = values_of(values, "position")
        deck.add_note(genanki.Note(
            model=model,
            fields=fields,
            tags=value_of(values, "tags").split(),
            guid=guid,
            due=int(position[0]) if position else 0))

    package = genanki.Package(deck)
    package.media_files = sorted(media)
    with temporary_file(out) as temporary:
        package.write_to_file(temporary)


# ---------------------------------------------------------------------------
# delete: remove notes from the Anki collection
# ---------------------------------------------------------------------------

def cmd_delete(guidfile, collectionpath, deckname):
    guids = [value_of(values, "guid")
             for values in records_of(read_records(guidfile), "guid")]
    # Collection() would create a new, empty collection for a wrong path
    if not os.path.isfile(collectionpath):
        raise ToolError("Cannot open the collection. Check the path and close Anki.")

    from anki.collection import Collection

    collectionpath = os.path.abspath(collectionpath)
    try:
        collection = Collection(collectionpath)
    except Exception as error:
        raise ToolError("Cannot open the collection. Check the path and close "
                        f"Anki first. {error}") from None

    try:
        deck_id = collection.decks.id_for_name(deckname)
        if deck_id is None:
            raise ToolError(f"The collection has no deck named {deckname}.")

        back_up(collection, collectionpath)

        note_ids = []
        for guid in guids:
            # a note that is already gone is not an error
            note_ids.extend(collection.db.list(
                "SELECT DISTINCT n.id FROM notes n JOIN cards c ON c.nid = n.id "
                "WHERE n.guid = ? AND (c.did = ? OR c.odid = ?)",
                guid, deck_id, deck_id))
        if note_ids:
            collection.remove_notes(note_ids)
    finally:
        collection.close()


def back_up(collection, collectionpath):
    """Write an Anki backup (.colpkg) to the profile's backups folder."""
    folder = os.path.join(os.path.dirname(collectionpath), "backups")
    os.makedirs(folder, exist_ok=True)
    if not collection.create_backup(
            backup_folder=folder, force=True, wait_for_completion=True):
        raise ToolError("Anki did not make a backup, so nothing was deleted.")


# ---------------------------------------------------------------------------
# Command line
# ---------------------------------------------------------------------------

class Parser(argparse.ArgumentParser):
    def error(self, message):
        # argparse would print its usage text and exit with 2
        raise ToolError(f"{self.prog}: {message}")


def parse_arguments(arguments):
    parser = Parser(prog="anki_tool.py", description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)

    read = commands.add_parser("read", help="exported deck to deck file")
    read.add_argument("apkg")
    read.add_argument("--deck", required=True)
    read.add_argument("-o", dest="out", required=True)

    guids = commands.add_parser("guids", help="GUIDs for deck names and fronts")
    guids.add_argument("input")
    guids.add_argument("-o", dest="out", required=True)

    render = commands.add_parser("render", help="PDF pages to PNG files")
    render.add_argument("pdffile")
    render.add_argument("-o", dest="folder", required=True)

    write = commands.add_parser("write", help="changed notes to an update .apkg")
    write.add_argument("changes")
    write.add_argument("--media", required=True)
    write.add_argument("-o", dest="out", required=True)

    delete = commands.add_parser("delete", help="delete notes from the collection")
    delete.add_argument("guidfile")
    delete.add_argument("--collection", required=True)
    delete.add_argument("--deck", required=True)

    return parser.parse_args(arguments)


def run_command(args):
    if args.command == "read":
        cmd_read(args.apkg, args.deck, args.out)
    elif args.command == "guids":
        cmd_guids(args.input, args.out)
    elif args.command == "render":
        cmd_render(args.pdffile, args.folder)
    elif args.command == "write":
        cmd_write(args.changes, args.media, args.out)
    elif args.command == "delete":
        cmd_delete(args.guidfile, args.collection, args.deck)


def main(arguments=None):
    try:
        args = parse_arguments(arguments)
        # standard error is kept for the one failure message
        with warnings.catch_warnings():
            warnings.simplefilter("ignore")
            run_command(args)
    except ToolError as error:
        print(error, file=sys.stderr)
        return 1
    except Exception as error:
        message = " ".join(str(error).split())
        print(f"{type(error).__name__}: {message}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
