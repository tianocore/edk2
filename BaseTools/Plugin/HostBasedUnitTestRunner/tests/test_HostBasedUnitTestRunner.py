# @file test_HostBasedUnitTestRunner.py
#
# Copyright (c) Microsoft Corporation.
# SPDX-License-Identifier: BSD-2-Clause-Patent
##

import importlib.util
from pathlib import Path
import re
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import Mock, patch
import xml.etree.ElementTree as ET

from edk2toollib.uefi.edk2.path_utilities import Edk2Path
from edk2toollib.utility_functions import RunCmd


plugin_path = Path(__file__).resolve().parents[1] / "HostBasedUnitTestRunner.py"
spec = importlib.util.spec_from_file_location("HostBasedUnitTestRunner", plugin_path)
runner_module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner_module)


class TestHostBasedUnitTestRunner(unittest.TestCase):
    def setUp(self):
        self.temp_dir = tempfile.TemporaryDirectory(prefix="host tests ")
        self.addCleanup(self.temp_dir.cleanup)
        self.workspace = Path(self.temp_dir.name)
        self.build_output = self.workspace / "Build" / "TestPkg"
        self.build_output.mkdir(parents=True)
        self.values = {
            "CI_BUILD_TYPE": "host_unit_test",
            "BUILD_OUTPUT_BASE": str(self.build_output),
            "WORKSPACE": str(self.workspace),
            "TARGET_ARCH": "X64",
            "TOOL_CHAIN_TAG": "GCC",
            "CI_PACKAGE_NAME": "TestPkg",
            "CODE_COVERAGE": "FALSE",
        }
        self.builder = SimpleNamespace(env=Mock(), edk2path=Mock())
        self.builder.env.GetValue.side_effect = lambda name, default=None: self.values.get(name, default)
        self.runner = runner_module.HostBasedUnitTestRunner()
        self.run_cmd = self.enterContext(patch.object(runner_module, "RunCmd", return_value=0))
        self.enterContext(patch.object(runner_module, "GetHostInfo", return_value=SimpleNamespace(os="WINDOWS")))
        self.shell_env = self.enterContext(patch.object(runner_module.shell_environment, "GetEnvironment"))
        self.gcc = self.enterContext(patch.object(self.runner, "gen_code_coverage_gcc", return_value=0))
        self.clang = self.enterContext(patch.object(self.runner, "gen_code_coverage_clang", return_value=0))
        self.msvc = self.enterContext(patch.object(self.runner, "gen_code_coverage_msvc", return_value=0))
        self.organize = self.enterContext(patch.object(self.runner, "organize_coverage", return_value=0))

    def add_test(self, arch="X64", result="<testsuites><testsuite name='suite'><testcase/></testsuite></testsuites>"):
        directory = self.build_output / arch
        directory.mkdir(exist_ok=True)
        executable = directory / "ExampleTest.exe"
        executable.touch()

        def run_test(cmd, parameters, **kwargs):
            if cmd == f'"{executable}"':
                Path(f"{executable}.GTEST.{arch}.result.xml").write_text(result, encoding="utf-8")
            return 0

        return run_test

    def test_no_tests_returns_success_without_coverage(self):
        self.values["CODE_COVERAGE"] = "TRUE"
        self.assertEqual(self.runner.do_post_build(self.builder), 0)
        self.gcc.assert_not_called()
        self.organize.assert_not_called()

    def test_empty_test_results_are_logged_for_every_architecture(self):
        self.values["TARGET_ARCH"] = "IA32 X64"
        runners = [self.add_test(arch, "<testsuites/>") for arch in ("IA32", "X64")]
        self.run_cmd.side_effect = lambda *args, **kwargs: max(run(*args, **kwargs) for run in runners)
        with self.assertLogs(level="ERROR") as logs:
            self.assertEqual(self.runner.do_post_build(self.builder), 2)
        self.assertEqual(sum("did not generate" in line for line in logs.output), 2)

    def test_empty_test_suite_is_a_failure(self):
        self.run_cmd.side_effect = self.add_test(result="<testsuites><testsuite name='empty'/></testsuites>")
        with self.assertLogs(level="ERROR") as logs:
            self.assertEqual(self.runner.do_post_build(self.builder), 1)
        self.assertTrue(any("empty" in line for line in logs.output))

    def test_coverage_supports_current_gcc_toolchains(self):
        self.run_cmd.side_effect = self.add_test()
        self.values["CODE_COVERAGE"] = "TRUE"
        for toolchain in ("GCC", "GCCNOLTO"):
            with self.subTest(toolchain=toolchain):
                self.values["TOOL_CHAIN_TAG"] = toolchain
                self.gcc.reset_mock()
                self.organize.reset_mock()
                self.assertEqual(self.runner.do_post_build(self.builder), 0)
                self.gcc.assert_called_once_with(self.builder)
                self.organize.assert_called_once_with(self.builder)

    def test_coverage_remains_enabled_by_default(self):
        self.run_cmd.side_effect = self.add_test()
        del self.values["CODE_COVERAGE"]
        self.values["TOOL_CHAIN_TAG"] = "VS2026"
        self.assertEqual(self.runner.do_post_build(self.builder), 0)
        self.msvc.assert_called_once_with(self.builder)

    def test_coverage_is_generated_once_after_all_architectures(self):
        self.values.update(TARGET_ARCH="IA32 X64", CODE_COVERAGE="TRUE")
        runners = [self.add_test(arch) for arch in ("IA32", "X64")]
        calls = []
        self.run_cmd.side_effect = lambda *args, **kwargs: (
            calls.append("test") or max(run(*args, **kwargs) for run in runners)
        )
        self.gcc.side_effect = lambda builder: calls.append("coverage") or 0
        self.assertEqual(self.runner.do_post_build(self.builder), 0)
        self.assertEqual(calls, ["test", "test", "coverage"])
        self.organize.assert_called_once_with(self.builder)

    def test_failed_coverage_is_not_reorganized(self):
        self.run_cmd.side_effect = self.add_test()
        self.values.update(CODE_COVERAGE="TRUE", TOOL_CHAIN_TAG="VS2026")
        self.msvc.return_value = 1
        self.assertEqual(self.runner.do_post_build(self.builder), 1)
        self.organize.assert_not_called()

    def test_reorganization_failure_preserves_test_failure_count(self):
        self.run_cmd.side_effect = self.add_test(result="<testsuites/>")
        self.values.update(CODE_COVERAGE="TRUE", TOOL_CHAIN_TAG="VS2026")
        self.organize.return_value = 1
        with self.assertLogs(level="ERROR"):
            self.assertEqual(self.runner.do_post_build(self.builder), 2)

    def test_reorganization_can_be_disabled(self):
        self.run_cmd.side_effect = self.add_test()
        self.values.update(CODE_COVERAGE="TRUE", CC_REORGANIZE="FALSE", TOOL_CHAIN_TAG="VS2026")
        self.assertEqual(self.runner.do_post_build(self.builder), 0)
        self.msvc.assert_called_once_with(self.builder)
        self.organize.assert_not_called()

    def test_clang_generates_the_package_report_expected_by_reorganization(self):
        self.add_test()
        with patch.object(self.runner, "clang_gen_profdata", return_value=0), \
                patch.object(self.runner, "clang_gen_lcov_xml", return_value=0) as generate:
            self.assertEqual(runner_module.HostBasedUnitTestRunner.gen_code_coverage_clang(
                self.runner, self.builder), 0)
        self.assertEqual(generate.call_args_list[1].args[3], str(self.build_output / "TestPkg_coverage.xml"))
        self.assertEqual(generate.call_args_list[-1].args[3], str(self.workspace / "Build" / "coverage.xml"))

    def test_gcc_exclusion_regex_is_quoted_without_escaped_alternation(self):
        with patch.object(self.runner, "get_lcov_version", return_value=2):
            self.assertEqual(runner_module.HostBasedUnitTestRunner.gen_code_coverage_gcc(
                self.runner, self.builder), 0)
        conversions = [call.args[1] for call in self.run_cmd.call_args_list
                       if call.args[0] == "lcov_cobertura" and "--excludes" in call.args[1]]
        self.assertEqual(len(conversions), 2)
        for command in conversions:
            match = re.search(r'--excludes "([^"]+)"', command)
            self.assertIsNotNone(match)
            self.assertIsNotNone(re.search(match.group(1), "MdePkg/Test/UnitTest/Test.c"))
            self.assertIsNotNone(re.search(match.group(1), "MdePkg/Test/Mock/Mock.c"))
            self.assertIsNone(re.search(match.group(1), "PlatformPkg/Library/EMULATION/Source.c"))

    def test_clang_exclusion_regex_keeps_platform_sources(self):
        profdata = self.build_output / "merged.profdata"
        profdata.touch()
        self.assertEqual(self.runner.clang_gen_lcov_xml(
            str(profdata), ["ExampleTest.exe"], str(self.build_output / "coverage.lcov"),
            str(self.build_output / "coverage.xml")), 0)
        command = self.run_cmd.call_args.args[1]
        match = re.search(r'--excludes "([^"]+)"', command)
        self.assertIsNotNone(match)
        self.assertIsNone(re.search(match.group(1), "PlatformPkg/Library/EMULATION/Source.c"))
        self.assertIsNotNone(re.search(match.group(1), "MdePkg/Test/UnitTest/Test.c"))
        self.assertIsNotNone(re.search(match.group(1), "MdePkg/Test/Mock/Mock.c"))

    def test_report_command_quotes_paths_and_filters(self):
        self.values.update(CC_FULL="TRUE", CC_FLATTEN="TRUE", CC_EXCLUDE="*Null*,*With Space*")
        database = str(self.build_output / "DATABASE.db")
        with patch.object(self.runner, "parse_workspace", return_value=database):
            self.assertEqual(runner_module.HostBasedUnitTestRunner.organize_coverage(
                self.runner, self.builder), 0)
        command = self.run_cmd.call_args.args[1]
        self.assertIn(f'--database "{database}"', command)
        self.assertIn(f'-ws "{self.workspace}"', command)
        self.assertIn(f'coverage "{self.build_output / "TestPkg_coverage.xml"}"', command)
        self.assertIn('--exclude "*Null*,*With Space*"', command)
        self.assertIn("--full", command)
        self.assertIn("--flatten", command)

    def test_report_without_package_uses_coverage_xml(self):
        self.values.update(CI_PACKAGE_NAME="", CC_EXCLUDE="")
        with patch.object(self.runner, "parse_workspace", return_value="DATABASE.db"):
            self.assertEqual(runner_module.HostBasedUnitTestRunner.organize_coverage(
                self.runner, self.builder), 0)
        command = self.run_cmd.call_args.args[1]
        self.assertIn(f'coverage "{self.build_output / "coverage.xml"}"', command)
        self.assertNotIn(" -p ", command)
        self.assertNotIn("--exclude", command)

    def test_msvc_quotes_paths_and_removes_config_files_on_failure(self):
        self.add_test()
        self.run_cmd.return_value = 1
        self.assertEqual(runner_module.HostBasedUnitTestRunner.gen_code_coverage_msvc(
            self.runner, self.builder), 1)
        self.assertFalse((self.build_output / "pkg-opencppcoverage.cfg").exists())
        command = self.run_cmd.call_args.args[1]
        self.assertIn(f'--source "{self.workspace}"', command)
        self.assertEqual(self.run_cmd.call_args.kwargs["workingdir"], str(self.workspace / "Build"))

    def test_msvc_merges_all_coverage_files_using_config_files(self):
        self.add_test()
        other_test = self.build_output / "X64" / "OtherTest.exe"
        other_test.touch()
        configs = []

        def collect_coverage(cmd, parameters, **kwargs):
            if "--config_file=" in parameters:
                config = parameters.split('--config_file="')[1].split('"')[0]
                configs.append(Path(config).read_text().splitlines())
            else:
                binary = parameters.split('"binary:')[1].split('"')[0]
                Path(binary).touch()
            return 0

        self.run_cmd.side_effect = collect_coverage
        self.assertEqual(runner_module.HostBasedUnitTestRunner.gen_code_coverage_msvc(
            self.runner, self.builder), 0)
        expected = {f"input_coverage={file}.cov" for file in (other_test, other_test.with_name("ExampleTest.exe"))}
        self.assertEqual(len(configs), 2)
        for config in configs:
            self.assertEqual(set(config), expected)
        self.assertFalse((self.build_output / "pkg-opencppcoverage.cfg").exists())
        self.assertFalse((self.build_output / "total-opencppcoverage.cfg").exists())

    def test_workspace_database_is_released_when_parsing_fails(self):
        self.builder.env.GetAllBuildKeyValues.return_value = {}
        self.builder.env.GetAllNonBuildKeyValues.return_value = {}
        with patch.object(runner_module, "Edk2DB") as database:
            database.return_value.parse.side_effect = RuntimeError("parse failed")
            with self.assertRaisesRegex(RuntimeError, "parse failed"):
                self.runner.parse_workspace(self.builder)
        database.return_value.engine.dispose.assert_called_once_with()

    def test_real_workspace_report_preserves_coverage_and_applies_options(self):
        package = self.workspace / "TestPkg"
        library = package / "Library"
        library.mkdir(parents=True)
        (package / "TestPkg.dec").write_text(
            "[Defines]\n  DEC_SPECIFICATION = 0x00010005\n  PACKAGE_NAME = TestPkg\n"
            "  PACKAGE_GUID = 45dd5670-ff40-4b79-bc18-1cf832f71f51\n  PACKAGE_VERSION = 0.1\n",
            encoding="utf-8")
        for index in (1, 2):
            (library / f"Example{index}.inf").write_text(
                f"[Defines]\n  INF_VERSION = 0x00010005\n  BASE_NAME = Example{index}\n"
                f"  FILE_GUID = 45dd5670-ff40-4b79-bc18-1cf832f71f5{index}\n"
                "  MODULE_TYPE = BASE\n  VERSION_STRING = 1.0\n"
                "[Sources]\n  Source.c\n  Missing.c\n  Null.c\n",
                encoding="utf-8")
        for filename in ("Source.c", "Missing.c", "Null.c"):
            (library / filename).write_text("int Function(void) { return 0; }\n", encoding="utf-8")
        self.builder.edk2path = Edk2Path(str(self.workspace), [])
        self.builder.env.GetAllBuildKeyValues.return_value = {}
        self.builder.env.GetAllNonBuildKeyValues.return_value = {"PACKAGES_PATH": ""}
        source_table = runner_module.SourceTable(n_jobs=1)
        inf_table = runner_module.InfTable(n_jobs=1)
        with patch.object(runner_module, "SourceTable", return_value=source_table), \
                patch.object(runner_module, "InfTable", return_value=inf_table):
            database = self.runner.parse_workspace(self.builder)
        report = self.build_output / "TestPkg_coverage.xml"
        original = (
            '<coverage><packages><package><classes><class name="Source" filename="TestPkg/Library/Source.c">'
            '<lines><line number="1" hits="3"/></lines></class></classes></package></packages></coverage>'
        )
        for full, flatten, expected_classes in (("FALSE", "FALSE", 2), ("TRUE", "FALSE", 4),
                                                ("FALSE", "TRUE", 1), ("TRUE", "TRUE", 2)):
            with self.subTest(full=full, flatten=flatten):
                self.values.update(CC_FULL=full, CC_FLATTEN=flatten)
                report.write_text(original, encoding="utf-8")
                with patch.object(self.runner, "parse_workspace", return_value=database), \
                        patch.object(runner_module, "RunCmd", wraps=RunCmd):
                    self.assertEqual(runner_module.HostBasedUnitTestRunner.organize_coverage(
                        self.runner, self.builder), 0)
                root = ET.parse(report).getroot()
                classes = root.findall(".//class")
                self.assertEqual(len(classes), expected_classes)
                self.assertFalse(any("Null.c" in item.attrib["filename"] for item in classes))
                covered = [item for item in classes if item.attrib["filename"].endswith("Source.c")]
                self.assertTrue(covered)
                for item in covered:
                    self.assertEqual(item.find("lines/line").attrib["hits"], "3")


if __name__ == "__main__":
    unittest.main()
