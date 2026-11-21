"""The python test of the planted bug for the decimal comma locale run
(pytests.sh with BH_LOCALE, and BH_TESTS set to this directory). It passes
in the C locale and has to fail in de_DE."""

import _bh_planted


def test_formatted_text():
    assert _bh_planted.Formatted.text(1.5) == "1.5"
