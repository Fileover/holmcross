"""owncard.py -- for the tests: a memory card of its own for a run, as when the port has never seen it"""
import shutil
from pathlib import Path


def own_card(card, copy):
    """copies it. What an earlier run has noted beside the copy (NAME.maps) would make this one another run, so it goes"""
    shutil.copy(card, copy)
    Path(str(copy) + '.maps').unlink(missing_ok=True)
