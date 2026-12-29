# @file test_LinuxGccToolChain.py
#
# Copyright (c) Microsoft Corporation. All rights reserved.
# SPDX-License-Identifier: BSD-2-Clause-Patent
##

import logging
import pathlib
import sys
import unittest
from unittest.mock import Mock, patch

sys.path.append(str(pathlib.Path(__file__).parent.parent))
import LinuxGccToolChain  # noqa: E402


class TestToolVersionReporting(unittest.TestCase):
    def setUp(self):
        self.plugin = LinuxGccToolChain.LinuxGccToolChain()
        self.plugin.Logger = Mock()
        self.aggregator = Mock()
        self.which = patch.object(LinuxGccToolChain.shutil, "which", return_value="tool")
        self.which.start()
        self.addCleanup(self.which.stop)
        aggregator = patch.object(
            LinuxGccToolChain.version_aggregator, "GetVersionAggregator", return_value=self.aggregator)
        aggregator.start()
        self.addCleanup(aggregator.stop)

    def report(self, name, output):
        def run_command(cmd, arguments, **kwargs):
            kwargs["outstream"].write(output)
            return 0

        with patch.object(LinuxGccToolChain, "RunCmd", side_effect=run_command) as run:
            self.plugin._report_tool_version(name, "tool", "--version")
        return run

    def test_linker_version_formats(self):
        for banner, expected in (
            ("GNU ld (GNU Binutils) 2.43\nCopyright notice\n", "2.43"),
            ("GNU ld (GNU Binutils for Ubuntu) 2.42\n", "2.42"),
            ("GNU ld (GNU Binutils) 2.43.1 vendor details\n", "2.43.1"),
            ("GNU ld (GNU Binutils) 2.42-4ubuntu2.3\n", "2.42-4ubuntu2.3"),
        ):
            with self.subTest(banner=banner):
                self.report("GNU_LD_X64", banner)
                self.aggregator.ReportVersion.assert_called_with(
                    "GNU_LD_X64", expected, LinuxGccToolChain.version_aggregator.VersionTypes.TOOL)

    def test_compiler_version_and_debug_logging(self):
        run = self.report("GCC_X64", "13.3.0\n")
        self.aggregator.ReportVersion.assert_called_with(
            "GCC_X64", "13.3.0", LinuxGccToolChain.version_aggregator.VersionTypes.TOOL)
        self.assertEqual(run.call_args.kwargs["logging_level"], logging.DEBUG)

    def test_unexpected_linker_banner_warns_and_preserves_output(self):
        self.report("GNU_LD_X64", "unrecognized linker banner\n")
        self.plugin.Logger.warning.assert_called_once()
        self.aggregator.ReportVersion.assert_called_with(
            "GNU_LD_X64", "unrecognized linker banner",
            LinuxGccToolChain.version_aggregator.VersionTypes.TOOL)


if __name__ == "__main__":
    unittest.main()
