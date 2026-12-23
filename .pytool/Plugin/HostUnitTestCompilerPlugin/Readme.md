# Host UnitTest Compiler Plugin

A CiBuildPlugin that compiles the dsc for host based unit test apps.
An IUefiBuildPlugin may be attached to this plugin that will run the unit tests and collect the results after successful compilation.

## Configuration

The package relative path of the DSC file to build.

``` yaml
"HostUnitTestCompilerPlugin": {
    "DscPath": "<path to dsc from root of pkg>"
}
```

### DscPath

Package relative path to the DSC file to build.

## Host Test Selection (opt-in)

By default the plugin builds the whole DSC and runs every test executable it
produces. It can instead build and run only the tests a change can affect:

1. Write a selection with `stuart_pr_eval`:

   ```bash
   stuart_pr_eval -c .pytool/CISettings.py --pr-target origin/master --host-test-selection selection.json
   ```

2. Pass the file to `stuart_ci_build` as the build variable `HOST_TEST_SELECTION`:

   ```bash
   stuart_ci_build -c .pytool/CISettings.py -p MdePkg -t NOOPT HOST_TEST_SELECTION=selection.json
   ```

When the file marks the package `SELECTED`, each listed test INF is built on
its own (`build -p <DSC> -m <test INF>`), then only those executables are run
and only they are used for code coverage. Pre-build plugins run once, for the
first test. Every instance of a test is run, including the
`<BASE_NAME>_<FILE_GUID>` executables of an INF the DSC lists more than once.
A selected test is a failure only when no architecture in `TARGET_ARCH` built it.

A selected test the DSC does not build for `TARGET_ARCH` with the current
defines (for example in an inactive `!if` branch) is skipped, as a full build
would skip it. `SELECTED` with no tests left builds and runs nothing for the
package.

In every other case the plugin does exactly what it does without the variable:
the package is `FULL` or missing from the file, the file cannot be read or has
an unknown `version` or a malformed entry, a selected test belongs to a DSC
other than `DscPath`, or more than half of the package's tests are selected
(one full build is then faster than many module builds).

In a `SELECTED` run the code coverage report covers only the selected tests.
With GCC this needs a clean build directory: lcov captures all coverage data
below `BUILD_OUTPUT_BASE`, so a reused directory can add data from tests that
ran earlier.

Results are reported the same way in both modes (JUnit XML from stuart and the
gtest/cmocka `*.result.xml` files), and `CODE_COVERAGE` works in both.

See the `stuart_pr_eval` documentation in edk2-pytool-extensions for how tests
are selected.

## Copyright

Copyright (c) Microsoft Corporation.
SPDX-License-Identifier: BSD-2-Clause-Patent

