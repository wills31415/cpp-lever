"""The circuit's writer: required in Actions, and its git credentials come from the environment."""

import os
import subprocess
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from common import WRITER_GIT, WRITER_TOKEN, writer_token  # noqa: E402


class WriterToken(unittest.TestCase):
    def test_required_in_actions(self):
        with mock.patch.dict(os.environ, {"GITHUB_ACTIONS": "true"}, clear=False):
            os.environ.pop(WRITER_TOKEN, None)
            with self.assertRaises(RuntimeError):
                writer_token()

    def test_optional_outside_actions(self):
        with mock.patch.dict(os.environ, {}, clear=False):
            os.environ.pop("GITHUB_ACTIONS", None)
            os.environ.pop(WRITER_TOKEN, None)
            self.assertIsNone(writer_token())

    def test_set(self):
        with mock.patch.dict(os.environ, {"GITHUB_ACTIONS": "true", WRITER_TOKEN: "t0ken"}):
            self.assertEqual(writer_token(), "t0ken")


class Credentials(unittest.TestCase):
    def test_helper_reads_the_environment(self):
        env = {**os.environ, WRITER_TOKEN: "t0ken", "GIT_TERMINAL_PROMPT": "0"}
        out = subprocess.run(["git", *WRITER_GIT, "credential", "fill"], env=env, check=True,
                             input="protocol=https\nhost=example.invalid\n\n", capture_output=True,
                             text=True).stdout
        self.assertIn("username=x-access-token", out)
        self.assertIn("password=t0ken", out)
        self.assertNotIn("t0ken", " ".join(WRITER_GIT))


if __name__ == "__main__":
    unittest.main()
