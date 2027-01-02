# @file HostUnitTestCompilerPlugin.py
##
# Copyright (c) Microsoft Corporation.
# SPDX-License-Identifier: BSD-2-Clause-Patent
##

import json
import logging
import os
import re
from edk2toollib.uefi.edk2.parsers.dsc_parser import DscParser
from edk2toollib.uefi.edk2.parsers.inf_parser import InfParser
from edk2toolext.environment.plugintypes.ci_build_plugin import ICiBuildPlugin
from edk2toolext.environment.uefi_build import UefiBuilder
from edk2toolext import edk2_logging
from edk2toolext.environment.var_dict import VarDict
from edk2toollib.utility_functions import GetHostInfo


class HostUnitTestCompilerPlugin(ICiBuildPlugin):
    """
    A CiBuildPlugin that compiles the dsc for host based unit test apps.
    An IUefiBuildPlugin may be attached to this plugin that will run the
    unit tests and collect the results after successful compilation.

    Configuration options:
    "HostUnitTestCompilerPlugin": {
        "DscPath": "<path to dsc from root of pkg>"
    }

    Opt-in: when the build variable HOST_TEST_SELECTION names a selection file
    written by stuart_pr_eval --host-test-selection, and that file selects test
    INFs for this package, only those are built (build -m) and run. In every
    other case the whole DSC is built and every test is run.
    """

    def GetTestName(self, packagename: str, environment: VarDict) -> tuple:
        """ Provide the testcase name and classname for use in reporting
            testclassname: a descriptive string for the testcase can include whitespace
            classname: should be patterned <packagename>.<plugin>.<optionally any unique condition>

            Args:
              packagename: string containing name of package to build
              environment: The VarDict for the test to run in
            Returns:
                a tuple containing the testcase name and the classname
                (testcasename, classname)
        """
        num,types = self.__GetHostUnitTestArch(environment)
        types = types.replace(" ", "_")

        return ("Compile and Run Host-Based UnitTests for " + packagename + " on arch " + types,
                packagename + ".HostUnitTestCompiler." + types)

    def RunsOnTargetList(self):
        return ["NOOPT"]

    #
    # Find the intersection of application types that can run on this host
    # and the TARGET_ARCH being build in this request.
    #
    # return tuple with (number of UEFI arch types, space separated string)
    def __GetHostUnitTestArch(self, environment):
        requested = environment.GetValue("TARGET_ARCH").split(' ')
        host = []
        if GetHostInfo().arch == 'x86':
            #assume 64bit can handle 64 and 32
            #assume 32bit can only handle 32
            ## change once IA32 issues resolved host.append("IA32")
            if GetHostInfo().bit == '64':
                host.append("X64")
                # VS20xx IA32 builds have known issues using OpenCppCoverage
                # Only enable IA32 builds on 64bit hosts when using clang or gcc
                if not environment.GetValue("TOOL_CHAIN_TAG", "").startswith('VS'):
                    host.append("IA32")
        elif GetHostInfo().arch == 'ARM':
            if GetHostInfo().bit == '64':
                host.append("AARCH64")

        willrun = set(requested) & set(host)
        return (len(willrun), " ".join(willrun))

    #
    # Read the test INFs the host test selection file selects for this package.
    #
    # return list of edk2 relative test INF paths, or None to build and run every test
    def __GetSelectedTests(self, packagename, dsc):
        selection_file = self._env.GetValue("HOST_TEST_SELECTION")
        if not selection_file:
            return None

        try:
            with open(os.path.abspath(selection_file), "r", encoding="utf-8") as f:
                selection = json.load(f)
            if selection.get("version") != 1:
                raise ValueError(f"unsupported version {selection.get('version')}")
            entry = selection["packages"].get(packagename)
            if not isinstance(entry, dict) or entry.get("decision") != "SELECTED":
                logging.info(f"Host test selection: {packagename} is not SELECTED. Building every test.")
                return None
            tests = entry["tests"]
            if not isinstance(tests, list):
                raise TypeError(f"tests of {packagename} is not a list")
            infs = []
            for test in tests:
                # A test selected from another DSC would not be built here: fall back rather than miss it
                if os.path.normcase(os.path.normpath(test["dsc"])) != os.path.normcase(os.path.normpath(dsc)):
                    logging.warning(f"Host test selection names {test['inf']} from {test['dsc']}, not {dsc}. Building every test.")
                    return None
                infs.append(test["inf"])
        except (OSError, ValueError, KeyError, TypeError, AttributeError) as e:
            logging.warning(f"Host test selection {selection_file} not used: {e!r}. Building every test.")
            return None
        return list(dict.fromkeys(infs))

    #
    # Read the INF at an edk2 relative path.
    #
    # return the InfParser, or None when the file does not exist
    def __ParseInf(self, inf, Edk2pathObj):
        abs_inf = Edk2pathObj.GetAbsolutePathOnThisSystemFromEdk2RelativePath(inf)
        if abs_inf is None or not os.path.isfile(abs_inf):
            return None
        inf_parser = InfParser()
        inf_parser.SetEdk2Path(Edk2pathObj)
        inf_parser.ParseFile(abs_inf)
        return inf_parser

    #
    # Keep the selected tests the DSC builds for TARGET_ARCH with the current defines, as a full build would.
    #
    # return list of edk2 relative test INF paths, or None to build and run every test
    def __ActiveSelectedTests(self, infs, dsc, Edk2pathObj):
        archs = set(self._env.GetValue("TARGET_ARCH").split())
        dp = DscParser()
        dp.SetEdk2Path(Edk2pathObj)
        dp.SetInputVars({**self._env.GetAllBuildKeyValues(),
                         "TARGET": self._env.GetValue("TARGET", ""),
                         "TOOL_CHAIN_TAG": self._env.GetValue("TOOL_CHAIN_TAG", "")})
        dp.ParseFile(dsc)
        active = {}
        for component, arch, _ in dp.Components:
            if arch.upper() in archs:
                abs_inf = Edk2pathObj.GetAbsolutePathOnThisSystemFromEdk2RelativePath(component)
                if abs_inf:
                    active.setdefault(os.path.normcase(abs_inf), component)

        kept = []
        for inf in infs:
            abs_inf = Edk2pathObj.GetAbsolutePathOnThisSystemFromEdk2RelativePath(inf)
            if abs_inf is None or not os.path.isfile(abs_inf):
                # The DSC still lists it, so a full build fails too
                kept.append(inf)
            elif os.path.normcase(abs_inf) in active:
                kept.append(inf)
            else:
                logging.info(f"Host test selection: {inf} is not built by {dsc} for {' '.join(sorted(archs))}. Skipping it.")

        test_count = 0
        for component in active.values():
            parser = self.__ParseInf(component, Edk2pathObj)
            if parser and parser.Dict.get("MODULE_TYPE", "").upper() == "HOST_APPLICATION" and not parser.LibraryClass:
                test_count += 1
        # Each selected test is a separate module build, so past half of the tests one full build is faster
        if 2 * len(kept) > test_count:
            logging.info(f"Host test selection: {len(kept)} of {test_count} tests selected. Building every test.")
            return None
        return kept

    #
    # Build each selected test INF on its own, then run only those test executables.
    #
    # return 0 on success
    def __BuildAndRunSelectedTests(self, infs, Edk2pathObj, PLM, PLMHelper):
        packages_path = os.pathsep.join(Edk2pathObj.PackagePathList)
        names = []
        for inf in infs:
            inf_parser = self.__ParseInf(inf, Edk2pathObj)
            if inf_parser is None:
                logging.error(f"Selected host test not found: {inf}")
                return 1
            abs_inf = Edk2pathObj.GetAbsolutePathOnThisSystemFromEdk2RelativePath(inf)
            names.append(inf_parser.Dict.get("BASE_NAME", os.path.splitext(os.path.basename(abs_inf))[0]))

            # A module build skips post-build, so the tests run once all are built
            logging.info(f"Building selected host test {inf}")
            self._env.SetValue("BUILDMODULE", abs_inf, "Set in HostUnitTestCompilerPlugin", True)
            builder = UefiBuilder()
            # Pre-build plugins scan the whole package; once is enough
            builder.SkipPreBuild = len(names) > 1
            ret = builder.Go(Edk2pathObj.WorkspacePath, packages_path, PLMHelper, PLM)
            if ret != 0:
                return ret

        self._env.SetValue("BUILDMODULE", "", "Set in HostUnitTestCompilerPlugin", True)
        self._env.SetValue("HOST_UNIT_TEST_EXECUTABLES", " ".join(names), "Set in HostUnitTestCompilerPlugin", True)
        runner = UefiBuilder()
        runner.SkipPreBuild = True
        runner.SkipBuild = True
        return runner.Go(Edk2pathObj.WorkspacePath, packages_path, PLMHelper, PLM)


    ##
    # External function of plugin.  This function is used to perform the task of the ICiBuildPlugin Plugin
    #
    #   - package is the edk2 path to package.  This means workspace/packagepath relative.
    #   - edk2path object configured with workspace and packages path
    #   - PkgConfig Object (dict) for the pkg
    #   - EnvConfig Object
    #   - Plugin Manager Instance
    #   - Plugin Helper Obj Instance
    #   - Junit Logger
    #   - output_stream the StringIO output stream from this plugin via logging
    def RunBuildPlugin(self, packagename, Edk2pathObj, pkgconfig, environment, PLM, PLMHelper, tc, output_stream=None):
        self._env = environment
        environment.SetValue("CI_BUILD_TYPE", "host_unit_test", "Set in HostUnitTestCompilerPlugin")

        # Parse the config for required DscPath element
        if "DscPath" not in pkgconfig:
            tc.SetSkipped()
            tc.LogStdError("DscPath not found in config file.  Nothing to compile for HostBasedUnitTests.")
            return -1

        if pkgconfig["DscPath"].strip() == "":
            tc.SetSkipped()
            tc.LogStdError("Package HostBasedUnitTest Dsc not assigned.")
            return -1

        AP = Edk2pathObj.GetAbsolutePathOnThisSystemFromEdk2RelativePath(packagename)

        APDSC = os.path.join(AP, pkgconfig["DscPath"].strip())
        AP_Path = Edk2pathObj.GetEdk2RelativePathFromAbsolutePath(APDSC)
        if AP is None or AP_Path is None or not os.path.isfile(APDSC):
            tc.SetFailed("Package HostBasedUnitTest Dsc not found: {0}".format(AP_Path), "FILE_NOT_FOUND")
            tc.LogStdError("Package HostBasedUnitTest Dsc not found.")
            return 1

        logging.info("Building {0}".format(AP_Path))
        self._env.SetValue("ACTIVE_PLATFORM", AP_Path, "Set in Compiler Plugin")
        num, RUNNABLE_ARCHITECTURES = self.__GetHostUnitTestArch(environment)
        if(num == 0):
            tc.SetSkipped()
            tc.LogStdError("No host architecture compatibility")
            return -1

        if not environment.SetValue("TARGET_ARCH",
                                    RUNNABLE_ARCHITECTURES,
                                    "Update Target Arch based on Host Support"):
            #use AllowOverride function since this is a controlled attempt to change
            environment.AllowOverride("TARGET_ARCH")
            if not environment.SetValue("TARGET_ARCH",
                                        RUNNABLE_ARCHITECTURES,
                                        "Update Target Arch based on Host Support"):
                raise RuntimeError("Can't Change TARGET_ARCH as required")

        # Parse DSC to check for SUPPORTED_ARCHITECTURES
        dp = DscParser()
        dp.SetBaseAbsPath(Edk2pathObj.WorkspacePath)
        dp.SetPackagePaths(Edk2pathObj.PackagePathList)
        dp.ParseFile(AP_Path)
        if "SUPPORTED_ARCHITECTURES" in dp.LocalVars:
            SUPPORTED_ARCHITECTURES = dp.LocalVars["SUPPORTED_ARCHITECTURES"].split('|')
            TARGET_ARCHITECTURES = environment.GetValue("TARGET_ARCH").split(' ')

            # Skip if there is no intersection between SUPPORTED_ARCHITECTURES and TARGET_ARCHITECTURES
            if len(set(SUPPORTED_ARCHITECTURES) & set(TARGET_ARCHITECTURES)) == 0:
                tc.SetSkipped()
                tc.LogStdError("No supported architecutres to build for host unit tests")
                return -1

        selected = self.__GetSelectedTests(packagename, AP_Path)
        if selected:
            selected = self.__ActiveSelectedTests(selected, AP_Path, Edk2pathObj)
        if selected is not None and len(selected) == 0:
            tc.LogStdOut("Host test selection: no host test of this package is affected.")
            tc.SetSuccess()
            return 0

        if selected is not None:
            logging.info("Host test selection: building and running {0} test(s)".format(len(selected)))
            ret = self.__BuildAndRunSelectedTests(selected, Edk2pathObj, PLM, PLMHelper)
        else:
            uefiBuilder = UefiBuilder()
            # do all the steps
            # WorkSpace, PackagesPath, PInHelper, PInManager
            ret = uefiBuilder.Go(Edk2pathObj.WorkspacePath, os.pathsep.join(Edk2pathObj.PackagePathList), PLMHelper, PLM)
        if ret != 0:  # failure:
            tc.SetFailed("Compile failed for {0}".format(packagename), "Compile_FAILED")
            tc.LogStdError("{0} Compile failed with error code {1} ".format(AP_Path, ret))
            return 1

        else:
            tc.SetSuccess()
            return 0
