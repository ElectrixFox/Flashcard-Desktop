"""Tests for anki_tool.py. Run with: python -m unittest -v

The collection tests need the anki package and are skipped without it. They
only ever use collections made in a temporary folder.
"""

import contextlib
import importlib.util
import io
import os
import tempfile
import time
import unittest

import anki_tool

HAS_ANKI = importlib.util.find_spec("anki") is not None
DECK = "Topology"


def run(*arguments):
    errors = io.StringIO()
    with contextlib.redirect_stderr(errors):
        code = anki_tool.main(list(arguments))
    return code, errors.getvalue()


class FolderTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def path(self, name):
        return os.path.join(self.folder, name)

    def run_ok(self, *arguments):
        code, errors = run(*arguments)
        self.assertEqual((code, errors), (0, ""))

    def make_pdf(self, name, texts):
        import pymupdf

        with pymupdf.open() as document:
            for text in texts:
                document.new_page(width=360, height=216).insert_text((20, 40), text)
            document.save(self.path(name))
        return self.path(name)


class RecordTests(FolderTest):
    def test_round_trip(self):
        records = [
            ("card", [("front", "\\alpha {x}\nrecord 2\n"), ("back", ""),
                      ("category", "Möbius — ∀ε 𝔽"), ("field", "a"),
                      ("field", "b\r\n")]),
            ("empty", []),
        ]
        anki_tool.write_records(self.path("a.txt"), records)
        self.assertEqual(anki_tool.read_records(self.path("a.txt")), records)
        self.assertEqual(os.listdir(self.folder), ["a.txt"])

    def test_exact_bytes(self):
        anki_tool.write_records(
            self.path("a.txt"), [("deck", [("id", "999"), ("name", "Topology")])])
        with open(self.path("a.txt"), "rb") as file:
            self.assertEqual(
                file.read(),
                b"FCX 1\nrecord 2\ndeck\nid 3\n999\nname 8\nTopology\n")

    def test_damaged_files(self):
        for data in (b"", b"FCX 2\n", b"FCX 1\nrecord 1\ndeck\n",
                     b"FCX 1\nrecord x\ndeck\n",
                     b"FCX 1\nrecord 1\ndeck\nid 9\n999\n",
                     b"FCX 1\nrecord 1\ndeck\nid -1\n999\n",
                     b"FCX 1\nrecord 1\ndeck\nid 2\n999\n",
                     b"FCX 1\nrecord 1\ndeck\nid 1\n\xff\n"):
            with open(self.path("a.txt"), "wb") as file:
                file.write(data)
            with self.subTest(data=data), self.assertRaises(anki_tool.ToolError):
                anki_tool.read_records(self.path("a.txt"))


class CommandTests(FolderTest):
    def test_failure_is_one_message_and_exit_1(self):
        for arguments in (["nonsense"], ["read"],
                          ["read", self.path("no.apkg"), "--deck", "x", "-o",
                           self.path("o")]):
            code, errors = run(*arguments)
            with self.subTest(arguments=arguments):
                self.assertEqual(code, 1)
                self.assertEqual(len(errors.strip().splitlines()), 1)
        self.assertEqual(os.listdir(self.folder), [])

    def test_guids(self):
        import genanki

        anki_tool.write_records(self.path("in"), [("front", [
            ("key", "0"), ("deck", DECK), ("front", "  A\n\t compact   space ")])])
        self.run_ok("guids", self.path("in"), "-o", self.path("out"))
        self.assertEqual(anki_tool.read_records(self.path("out")), [("guid", [
            ("key", "0"),
            ("guid", genanki.guid_for(DECK, "A compact space"))])])

    def test_render(self):
        pdf = self.make_pdf("cards.pdf", ["one", "two", "three", "four"])
        pictures = self.path("pictures")
        self.run_ok("render", pdf, "-o", pictures)
        pages = anki_tool.read_records(os.path.join(pictures, "pages.txt"))
        names = [anki_tool.value_of(v, "file") for _, v in pages]
        self.assertEqual([anki_tool.value_of(v, "number") for _, v in pages],
                         ["1", "2", "3", "4"])
        self.assertEqual(sorted(os.listdir(pictures)),
                         sorted(names + ["pages.txt"]))

        self.run_ok("render", pdf, "-o", pictures)
        self.assertEqual(
            anki_tool.read_records(os.path.join(pictures, "pages.txt")), pages)
        self.assertEqual(sorted(os.listdir(self.folder)),
                         ["cards.pdf", "pictures"])

    def test_render_keeps_other_folders(self):
        pdf = self.make_pdf("cards.pdf", ["one"])
        code, _ = run("render", pdf, "-o", self.folder)
        self.assertEqual(code, 1)
        self.assertTrue(os.path.isfile(pdf))

    def test_render_bad_pdf(self):
        with open(self.path("bad.pdf"), "wb") as file:
            file.write(b"not a pdf")
        code, errors = run("render", self.path("bad.pdf"), "-o", self.path("p"))
        self.assertEqual(code, 1)
        self.assertEqual(len(errors.strip().splitlines()), 1)
        self.assertEqual(os.listdir(self.folder), ["bad.pdf"])


@unittest.skipUnless(HAS_ANKI, "the anki package is not installed")
class CollectionTests(FolderTest):
    """The whole cycle: export, read, change, write, import, delete."""

    def setUp(self):
        super().setUp()
        from anki.collection import Collection

        self.collectionpath = self.path("collection.anki2")
        self.col = Collection(self.collectionpath)
        self.addCleanup(lambda: self.col.db and self.col.close())

    def make_deck_in_anki(self):
        """A note type and notes made by Anki itself."""
        models = self.col.models
        model = models.new("Cards")
        for name in ("Front", "Back", "Question", "Answer"):
            models.add_field(model, models.new_field(name))
        template = models.new_template("Card 1")
        template["qfmt"] = "{{Front}}{{Question}}"
        template["afmt"] = "{{FrontSide}}<hr id=answer>{{Back}}{{Answer}}"
        models.add_template(model, template)
        models.add_dict(model)
        model = models.by_name("Cards")
        deck_id = self.col.decks.id(DECK)
        for number in (1, 2):
            note = self.col.new_note(model)
            note["Front"] = f"old front {number}"
            note["Back"] = f"old back {number}"
            note["Question"] = "typed"
            note.tags = ["definition", "mine"]
            self.col.add_note(note, deck_id)

    def make_deck_with_genanki(self):
        """A note type and notes imported from a genanki package."""
        import genanki

        model = genanki.Model(
            1607392319, "Cards",
            fields=[{"name": n} for n in ("Front", "Back", "Question", "Answer")],
            templates=[{"name": "Card 1", "qfmt": "{{Front}}{{Question}}",
                        "afmt": "{{FrontSide}}<hr id=answer>{{Back}}{{Answer}}"}])
        deck = genanki.Deck(2059400110, DECK)
        for number in (1, 2):
            deck.add_note(genanki.Note(
                model, [f"old front {number}", f"old back {number}", "typed", ""],
                tags=["definition", "mine"], guid=f"guid{number}"))
        genanki.Package(deck).write_to_file(self.path("first.apkg"))
        self.import_package(self.path("first.apkg"))

    def import_package(self, path):
        from anki.collection import (ImportAnkiPackageOptions,
                                     ImportAnkiPackageRequest)

        # learning progress and deck presets off; everything else is default
        return self.col.import_anki_package(ImportAnkiPackageRequest(
            package_path=path,
            options=ImportAnkiPackageOptions(with_scheduling=False,
                                             with_deck_configs=False)))

    def export_package(self, path):
        from anki.collection import DeckIdLimit, ExportAnkiPackageOptions

        self.col.export_anki_package(
            out_path=path,
            options=ExportAnkiPackageOptions(
                with_scheduling=True, with_media=True, with_deck_configs=False,
                legacy=True),
            limit=DeckIdLimit(self.col.decks.id_for_name(DECK)))

    def review_first_card(self):
        self.col.decks.select(self.col.decks.id_for_name(DECK))
        self.col.sched.answerCard(self.col.sched.getCard(), 4)

    def scheduling(self):
        return self.col.db.all(
            "SELECT c.id, c.type, c.queue, c.due, c.ivl, c.reps, "
            "(SELECT count() FROM revlog WHERE cid = c.id) "
            "FROM cards c JOIN notes n ON n.id = c.nid ORDER BY c.id LIMIT 2")

    def notes(self):
        return {self.col.get_note(i).guid: self.col.get_note(i)
                for i in self.col.find_notes("")}

    def read_exported_deck(self):
        self.export_package(self.path("export.apkg"))
        self.run_ok("read", self.path("export.apkg"), "--deck", DECK,
                    "-o", self.path("cards.deck"))
        return anki_tool.read_records(self.path("cards.deck"))

    def check_update_keeps_history(self):
        self.review_first_card()
        before = self.scheduling()
        self.assertEqual(before[0][6], 1)
        records = self.read_exported_deck()
        self.assertEqual([t for t, _ in records],
                         ["deck", "notetype", "note", "note"])

        pdf = self.make_pdf("cards.pdf", ["new front", "new back"])
        self.run_ok("render", pdf, "-o", self.path("pictures"))
        front, back = [
            anki_tool.value_of(v, "file") for _, v in anki_tool.read_records(
                self.path(os.path.join("pictures", "pages.txt")))]

        # edit the first note and add one
        deck, notetype, first, _ = records
        guid = anki_tool.value_of(first[1], "guid")
        fields = [f'<img src="{front}">', f'<img src="{back}">', "", ""]

        def note(guid, noteid, tags, extra):
            return ("note", [
                ("guid", guid), ("noteid", noteid),
                ("notetype", anki_tool.value_of(notetype[1], "id")),
                ("tags", tags)] + [("field", f) for f in fields] + extra)

        anki_tool.write_records(self.path("changes.txt"), [
            deck, notetype,
            note(guid, anki_tool.value_of(first[1], "noteid"), "theorem mine", []),
            note("newguid", "0", "lemma", [("position", "3")]),
        ])
        # Anki only updates a note if the incoming one has a later second
        time.sleep(1.1)
        self.run_ok("write", self.path("changes.txt"), "--media",
                    self.path("pictures"), "-o", self.path("update.apkg"))
        result = self.import_package(self.path("update.apkg"))

        notes = self.notes()
        self.assertEqual(len(notes), 3, result.log)
        self.assertEqual(notes[guid].fields, fields, result.log)
        self.assertEqual(sorted(notes[guid].tags), ["mine", "theorem"])
        self.assertEqual(notes["newguid"].fields, fields)
        self.assertEqual(self.scheduling(), before)
        self.assertEqual(len(self.col.models.all_names_and_ids()),
                         self.model_count)
        self.assertTrue(self.col.media.have(front))
        self.assertTrue(self.col.media.have(back))

    def test_update_of_a_note_type_made_in_anki(self):
        self.make_deck_in_anki()
        self.model_count = len(self.col.models.all_names_and_ids())
        self.check_update_keeps_history()

    def test_update_of_a_note_type_made_by_genanki(self):
        self.make_deck_with_genanki()
        self.model_count = len(self.col.models.all_names_and_ids())
        self.check_update_keeps_history()

    def test_read_unknown_deck_and_new_format(self):
        from anki.collection import DeckIdLimit, ExportAnkiPackageOptions

        self.make_deck_in_anki()
        self.export_package(self.path("export.apkg"))
        code, errors = run("read", self.path("export.apkg"), "--deck", "Nope",
                           "-o", self.path("o"))
        self.assertEqual(code, 1)
        self.assertIn(DECK, errors)

        self.col.export_anki_package(
            out_path=self.path("new.apkg"),
            options=ExportAnkiPackageOptions(legacy=False),
            limit=DeckIdLimit(self.col.decks.id_for_name(DECK)))
        code, errors = run("read", self.path("new.apkg"), "--deck", DECK,
                           "-o", self.path("o"))
        self.assertEqual(code, 1)
        self.assertIn("older Anki versions", errors)
        self.assertFalse(os.path.exists(self.path("o")))

    def delete(self, guids, deckname=DECK):
        anki_tool.write_records(self.path("delete.txt"), [
            ("guid", [("key", str(i)), ("guid", g)]) for i, g in enumerate(guids)])
        return run("delete", self.path("delete.txt"), "--collection",
                   self.collectionpath, "--deck", deckname)

    def reopen(self):
        from anki.collection import Collection

        self.col = Collection(self.collectionpath)

    def test_delete(self):
        self.make_deck_with_genanki()
        self.col.close()

        self.assertEqual(self.delete(["guid1", "missing"]), (0, ""))
        # running it again, as after an interrupted confirm, also succeeds
        self.assertEqual(self.delete(["guid1", "missing"]), (0, ""))

        self.assertTrue(any(name.endswith(".colpkg")
                            for name in os.listdir(self.path("backups"))))
        self.reopen()
        self.assertEqual(list(self.notes()), ["guid2"])

    def test_delete_refuses(self):
        self.make_deck_with_genanki()

        code, errors = self.delete(["guid1"])  # still open here, as in Anki
        self.assertEqual(code, 1)
        self.assertIn("close Anki", errors)

        self.col.close()
        code, _ = self.delete(["guid1"], "Wrong deck")
        self.assertEqual(code, 1)
        self.reopen()
        self.assertEqual(len(self.notes()), 2)


if __name__ == "__main__":
    unittest.main()
