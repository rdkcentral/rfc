#!/bin/sh
####################################################################################
# If not stated otherwise in this file or this component's Licenses.txt file the
# following copyright and licenses apply:
#
# Copyright 2024 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
####################################################################################

RESULT_DIR="/tmp/rfc_test_report"
mkdir -p "$RESULT_DIR"

echo "ENABLE_MAINTENANCE=false" >> /etc/device.properties

rm -rf /opt/rfc.properties
# Run L2 Test cases
TEST_STATUS=0
pytest() {
    command pytest "$@"
    rc=$?
    if [ "$rc" -ne 0 ]; then TEST_STATUS=1; fi
    return "$rc"
}

pytest --json-report --json-report-summary --json-report-file $RESULT_DIR/rfc_unknown_accountid.json test/functional-tests/tests/test_rfc_unknown_accountid.py

pytest --json-report --json-report-summary --json-report-file $RESULT_DIR/rfc_rfc_webpa.json test/functional-tests/tests/test_rfc_webpa.py

# Capture, filter, and report coverage for both L2 suites
if [ "${RFC_L2_COVERAGE:-0}" = "1" ]; then
    COV_DIR="/tmp/l2_coverage"
    # rfcMgr must exit normally so gcov writes its .gcda counters
    pkill -TERM -x rfcMgr 2>/dev/null
    i=0; while [ $i -lt 30 ] && pgrep -x rfcMgr >/dev/null 2>&1; do i=$((i+1)); sleep 1; done

    lcov --capture --directory "$(pwd)" --base-directory "$(pwd)" --output-file "$COV_DIR/coverage_test.info" &&
    lcov --add-tracefile "$COV_DIR/coverage_base.info" --add-tracefile "$COV_DIR/coverage_test.info" \
         --output-file "$COV_DIR/coverage_merged.info" &&
    lcov --remove "$COV_DIR/coverage_merged.info" '/usr/*' '*/gtest/*' '*/mocks/*' '*/rfcapi/rfcapi_test.cpp' '*/conftest.c' \
         --output-file "$COV_DIR/coverage.info" &&
    genhtml "$COV_DIR/coverage.info" --output-directory "$COV_DIR/html" --title "RFC L2 Runtime Coverage" ||
    TEST_STATUS=1
fi

exit "$TEST_STATUS"
