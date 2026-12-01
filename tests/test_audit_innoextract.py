"""Offline tests of pinned Innoextract acquisition."""
import io
import unittest
from unittest.mock import patch
from tools import audit_innoextract as audit


class PinnedDownloadTests(unittest.TestCase):
    def test_primary_release_asset(self):
        blob = b"fixture"
        with patch.object(audit, "SHA256", audit.sha(blob)), patch.object(
            audit.urllib.request, "urlopen", return_value=io.BytesIO(blob)
        ) as fetch:
            self.assertEqual(audit.download_pinned_archive(), blob)
            fetch.assert_called_once_with(audit.MIRROR, timeout=60)

    def test_network_failure_falls_back(self):
        blob = b"fixture"
        with patch.object(audit, "SHA256", audit.sha(blob)), patch.object(
            audit.urllib.request, "urlopen", side_effect=[OSError("DNS"), io.BytesIO(blob)]
        ) as fetch:
            self.assertEqual(audit.download_pinned_archive(), blob)
            self.assertEqual([c.args[0] for c in fetch.call_args_list], [audit.MIRROR, audit.URL])

    def test_invalid_archive_never_accepted(self):
        with patch.object(audit, "SHA256", audit.sha(b"expected")), patch.object(
            audit.urllib.request, "urlopen", side_effect=[io.BytesIO(b"wrong"), io.BytesIO(b"also wrong")]
        ):
            with self.assertRaises(RuntimeError):
                audit.download_pinned_archive()

    def test_invalid_primary_valid_fallback(self):
        blob = b"fixture"
        with patch.object(audit, "SHA256", audit.sha(blob)), patch.object(
            audit.urllib.request, "urlopen", side_effect=[io.BytesIO(b"wrong"), io.BytesIO(blob)]
        ):
            self.assertEqual(audit.download_pinned_archive(), blob)


if __name__ == "__main__":
    unittest.main()
