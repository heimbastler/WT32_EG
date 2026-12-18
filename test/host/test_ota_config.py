import runpy
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[2] / "scripts" / "ota_config.py"


class FakeEnvironment:
    def __init__(self, project_dir):
        self.project_dir = project_dir
        self.values = {}

    def subst(self, value):
        self.assert_project_dir = value
        return str(self.project_dir)

    def Replace(self, **kwargs):
        self.values.update(kwargs)

    def Append(self, **kwargs):
        for key, values in kwargs.items():
            self.values.setdefault(key, []).extend(values)


def load_config(project_dir):
    env = FakeEnvironment(project_dir)
    runpy.run_path(
        str(SCRIPT),
        init_globals={"Import": lambda _: None, "env": env},
    )
    return env


class OtaConfigTests(unittest.TestCase):
    def test_reads_ignored_local_ota_host_and_password(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            project = Path(temp_dir)
            (project / "src").mkdir()
            (project / "src" / "config.h").write_text(
                '#define OTA_HOST "192.0.2.10"\n'
                '#define OTA_PASSWORD "local-test-password-123"\n',
                encoding="utf-8",
            )

            env = load_config(project)

            self.assertEqual(env.values["UPLOAD_PORT"], "192.0.2.10")
            self.assertEqual(env.values["UPLOAD_FLAGS"], ["--auth=local-test-password-123"])

    def test_rejects_placeholder_password(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            project = Path(temp_dir)
            (project / "src").mkdir()
            (project / "src" / "config.h").write_text(
                '#define OTA_HOST "192.0.2.10"\n'
                '#define OTA_PASSWORD "CHANGE_ME_TO_A_UNIQUE_RANDOM_PASSWORD"\n',
                encoding="utf-8",
            )

            with self.assertRaisesRegex(RuntimeError, "unique OTA_PASSWORD"):
                load_config(project)

    def test_uses_temporary_upload_password_for_rotation(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            project = Path(temp_dir)
            (project / "src").mkdir()
            (project / "src" / "config.h").write_text(
                '#define OTA_HOST "192.0.2.10"\n'
                '#define OTA_PASSWORD "new-local-password-456"\n'
                '#define OTA_UPLOAD_PASSWORD "old-local-password-123"\n',
                encoding="utf-8",
            )

            env = load_config(project)

            self.assertEqual(env.values["UPLOAD_FLAGS"], ["--auth=old-local-password-123"])

    def test_requires_local_config(self):
        with tempfile.TemporaryDirectory() as temp_dir:
            with self.assertRaisesRegex(RuntimeError, "src/config.h is required"):
                load_config(Path(temp_dir))


if __name__ == "__main__":
    unittest.main()
