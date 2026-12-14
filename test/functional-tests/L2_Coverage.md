# RFC L2 Coverage Report

**Generated:** 2026-12-14  
**Component:** `RFC` (`rfcMgr, rfcapi, tr181api, utils`)  
**Test suite:** `test/functional-tests/tests`  
**Coverage tool:** lcov (source-level instrumentation via `--coverage`)

---

## 1. Executive Summary

**L2 Test Coverage**

| Metric | Value |
|---|:---:|
| Source functions found (lcov) | 144 |
| Functions hit (lcov) | 76 |
| Functions not hit (lcov) | 68 |
| Current functional coverage (lcov) | 52.8% |
| Target L2 functional coverage | No policy gate configured |

> Function counts and hits use lcov FNF/FNH records from matched source files.
> Source discovery includes C and C++ files under `rfcMgr, rfcapi, tr181api, utils/**/*.{c,cc,cpp,cxx}`; coverage is limited to files recorded by lcov.

**L2 Test Summary**

| Metric | Value |
|---|:---:|
| Feature files | 21 |
| Feature scenarios | 39 |
| Pytest files | 21 |
| Test functions (`test_*`) | 38 |
| Mapped feature/test pairs | 21 / 21 |
| Unmatched test files | 0 |
| Line coverage (lcov) | 42.7% (1091 of 2553 lines) |

> Function totals are read from lcov rather than inferred from a source-code heuristic.
> Disabled test functions (skip markers or commented definitions): 0;
> files with no enabled test functions: 0.
> Test counts include skipped definitions and are not pass/fail results. Skip counts are
> estimates; conditional, class-level and module-level skips are not evaluated.

---

## 2. Feature ↔ Test Mapping

### 2.1 Mapped Pairs

| # | Feature File | Scenarios | Test File | Tests | Status |
|:---:|---|:---:|---|:---:|:---:|
| 1 | `rfc_data.feature` | 2 | `test_rfc_xconf_rfc_data.py` | 3 | PASS |
| 2 | `rfc_device_offline_status.feature` | 1 | `test_rfc_device_offline_status.py` | 1 | PASS |
| 3 | `rfc_direct_block.feature` | 2 | `test_rfc_direct_block.py` | 2 | PASS |
| 4 | `rfc_dynamic_cert_selector.feature` | 1 | `test_rfc_dynamic_static_cert_selector.py` | 1 | PASS |
| 5 | `rfc_factory_reset.feature` | 3 | `test_rfc_factory_reset.py` | 4 | PASS |
| 6 | `rfc_feature_enable.feature` | 3 | `test_rfc_feature_enable.py` | 1 | **GAP** (2 missing) |
| 7 | `rfc_feature_name_validation.feature` | 1 | `test_rfc_feature_name_validation.py` | 1 | PASS |
| 8 | `rfc_initialization_failure.feature` | 2 | `test_rfc_initialization_failure.py` | 2 | PASS |
| 9 | `rfc_override_rfc_prop.feature` | 3 | `test_rfc_override_rfc_prop.py` | 2 | **GAP** (1 missing) |
| 10 | `rfc_reboot_required.feature` | 2 | `test_rfc_xconf_reboot.py` | 2 | PASS |
| 11 | `rfc_setget_param.feature` | 2 | `test_rfc_setget_param.py` | 2 | PASS |
| 12 | `rfc_single_instance_run.feature` | 1 | `test_rfc_single_instance_run.py` | 1 | PASS |
| 13 | `rfc_static_cert_selector.feature` | 1 | `test_rfc_static_cert_selector.py` | 1 | PASS |
| 14 | `rfc_tr181_setget_local_param.feature` | 2 | `test_rfc_tr181_setget_local_param.py` | 2 | PASS |
| 15 | `rfc_trigger_reboot.feature` | 1 | `test_rfc_trigger_reboot.py` | 1 | PASS |
| 16 | `rfc_unknown_accountid.feature` | 1 | `test_rfc_unknown_accountid.py` | 1 | PASS |
| 17 | `rfc_valid_accountid.feature` | 2 | `test_rfc_valid_accountid.py` | 2 | PASS |
| 18 | `rfc_webpa.feature` | 2 | `test_rfc_webpa.py` | 2 | PASS |
| 19 | `rfc_xconf_communication.feature` | 3 | `test_rfc_xconf_communication.py` | 3 | PASS |
| 20 | `rfc_xconf_configsetHash_time.feature` | 3 | `test_rfc_xconf_configsethash_time.py` | 3 | PASS |
| 21 | `rfc_xconf_request_params.feature` | 1 | `test_rfc_xconf_request_params.py` | 1 | PASS |
| | **Totals** | **39** | | **38** | |

> PASS means the test-definition count meets the scenario count, not that tests passed.
> Matching uses the same relative directory and feature stem, with an optional
> test_ prefix and explicit aliases for renamed test modules. Scenario Outline rows
> and parametrized cases are not expanded.

### 2.2 Tests Exceeding Scenario Count

> Extra functions can include setup/teardown split more granularly than feature scenarios.

| Feature File | Scenarios | Test File | Tests | Extra |
|---|:---:|---|:---:|:---:|
| `rfc_data.feature` | 2 | `test_rfc_xconf_rfc_data.py` | 3 | +1 |
| `rfc_factory_reset.feature` | 3 | `test_rfc_factory_reset.py` | 4 | +1 |

### 2.3 Orphan Tests (test exists, no feature file)

| Test File | Tests | Note |
|---|:---:|---|

### 2.4 Orphan Features (feature exists, no test file)

| Feature File | Scenarios | Note |
|---|:---:|---|

---

## 3. Source Module Coverage (lcov)

| Module | Lines | Functions | Coverage Bar |
|---|:---:|:---:|---|
| `rfcMgr/rfc_main.cpp` | 69.6% (39/56) | 60.0% (3/5) | `██████████████░░░░░░` |
| `rfcMgr/rfc_manager.cpp` | 43.9% (108/246) | 64.3% (9/14) | `█████████░░░░░░░░░░░` |
| `rfcMgr/rfc_common.cpp` | 20.0% (30/150) | 60.0% (6/10) | `████░░░░░░░░░░░░░░░░` |
| `rfcMgr/mtlsUtils.cpp` | 69.7% (23/33) | 100.0% (1/1) | `██████████████░░░░░░` |
| `rfcMgr/rfc_xconf_handler.cpp` | 78.1% (857/1097) | 93.2% (55/59) | `████████████████░░░░` |
| `rfcMgr/xconf_handler.cpp` | 94.4% (34/36) | 100.0% (2/2) | `███████████████████░` |
| `docker-device-mgt-service-test/native-platform/mock-rfc-providers/rfc_provider.c` | — | — | no data |
| `rfcMgr/gtest/gtest_main.cpp` | — | — | no data |
| `rfcMgr/gtest/gtest_rfcapi.cpp` | — | — | no data |
| `rfcMgr/gtest/gtest_tr181api.cpp` | — | — | no data |
| `rfcMgr/gtest/gtest_utils.cpp` | — | — | no data |
| `rfcMgr/gtest/mocks/Iarm.cpp` | — | — | no data |
| `rfcMgr/gtest/mocks/common_device_api.c` | — | — | no data |
| `rfcMgr/gtest/mocks/curl_debug.c` | — | — | no data |
| `rfcMgr/gtest/mocks/downloadUtil.c` | — | — | no data |
| `rfcMgr/gtest/mocks/json_parse.c` | — | — | no data |
| `rfcMgr/gtest/mocks/jsonlog.c` | — | — | no data |
| `rfcMgr/gtest/mocks/mock_curl.cpp` | — | — | no data |
| `rfcMgr/gtest/mocks/rdk_fwdl_utils.c` | — | — | no data |
| `rfcMgr/gtest/mocks/rdkcertselector.cpp` | — | — | no data |
| `rfcMgr/gtest/mocks/rdkv_cdl_log_wrapper.c` | — | — | no data |
| `rfcMgr/gtest/mocks/rfcMgr_stubs.cpp` | — | — | no data |
| `rfcMgr/gtest/mocks/secure_wrapper.c` | — | — | no data |
| `rfcMgr/gtest/mocks/system_utils.c` | — | — | no data |
| `rfcMgr/gtest/mocks/tr181_store_writer.cpp` | — | — | no data |
| `rfcMgr/gtest/mocks/urlHelper.c` | — | — | no data |
| `rfcMgr/gtest/mocks/wdmp-c/wdmp-c.c` | — | — | no data |
| `rfcMgr/gtest/mocks/wdmp-c/wdmp_internal.c` | — | — | no data |
| `rfcapi/rfcapi.cpp` | 0.0% (0/450) | 0.0% (0/14) | `░░░░░░░░░░░░░░░░░░░░` |
| `rfcapi/rfcapi_test.cpp` | — | — | no data |
| `test/gtest_main.cpp` | — | — | no data |
| `test/rfcTest.cpp` | — | — | no data |
| `tr181api/tr181api.cpp` | 0.0% (0/201) | 0.0% (0/12) | `░░░░░░░░░░░░░░░░░░░░` |
| `utils/jsonhandler.cpp` | 0.0% (0/122) | 0.0% (0/9) | `░░░░░░░░░░░░░░░░░░░░` |
| `utils/tr181utils.cpp` | 0.0% (0/145) | 0.0% (0/11) | `░░░░░░░░░░░░░░░░░░░░` |
| `utils/trsetutils.cpp` | 0.0% (0/17) | 0.0% (0/7) | `░░░░░░░░░░░░░░░░░░░░` |

> Only trace records matched to source files in this module contribute to line coverage.
> Ambiguous source paths are excluded; keep source-relative paths in the tracefile.

---

## 4. Per-Behavior Coverage Detail

> Module-supplied assessment; not inferred from lcov or test counts.

Runtime function and line coverage is produced by the aggregate RFC L2 suite.
Feature and test counts are static traceability signals, not proof of scenario pass or source execution.

---

## 5. Scenario-to-Test Gap Analysis

| Feature File | Scenarios | Tests | Missing |
|---|:---:|:---:|:---:|
| `rfc_feature_enable.feature` | 3 | 1 | **2** |
| `rfc_override_rfc_prop.feature` | 3 | 2 | **1** |

> Unmatched features are listed in section 2.4; counts alone do not prove behavior coverage.

---

## 6. Gap Recommendations

> Module-supplied recommendations; review when the implementation or tests change.

Review aggregate runtime coverage after each PR and add targeted L2 cases for uncovered RFC execution paths.
Keep unit-test counters excluded from L2 artifacts.

---

## 7. Test Infrastructure Notes

L2 runs in the native-platform container against the mock-xconf service.
LCOV is filtered to RFC production roots and excludes /usr, gtest, and mocks.
Coverage collection requires normal rfcMgr process exits so the gcov runtime writes .gcda counters.
Function and line totals come from lcov FNF/FNH/LH/LF records; HTML from genhtml is the detailed runtime evidence.
The report is aggregate and does not attribute coverage to individual features or tests.

---

## 8. Appendix: File Inventory

### Feature Files

| # | File | Scenarios |
|:---:|---|:---:|
| 1 | `rfc_data.feature` | 2 |
| 2 | `rfc_device_offline_status.feature` | 1 |
| 3 | `rfc_direct_block.feature` | 2 |
| 4 | `rfc_dynamic_cert_selector.feature` | 1 |
| 5 | `rfc_factory_reset.feature` | 3 |
| 6 | `rfc_feature_enable.feature` | 3 |
| 7 | `rfc_feature_name_validation.feature` | 1 |
| 8 | `rfc_initialization_failure.feature` | 2 |
| 9 | `rfc_override_rfc_prop.feature` | 3 |
| 10 | `rfc_reboot_required.feature` | 2 |
| 11 | `rfc_setget_param.feature` | 2 |
| 12 | `rfc_single_instance_run.feature` | 1 |
| 13 | `rfc_static_cert_selector.feature` | 1 |
| 14 | `rfc_tr181_setget_local_param.feature` | 2 |
| 15 | `rfc_trigger_reboot.feature` | 1 |
| 16 | `rfc_unknown_accountid.feature` | 1 |
| 17 | `rfc_valid_accountid.feature` | 2 |
| 18 | `rfc_webpa.feature` | 2 |
| 19 | `rfc_xconf_communication.feature` | 3 |
| 20 | `rfc_xconf_configsetHash_time.feature` | 3 |
| 21 | `rfc_xconf_request_params.feature` | 1 |
| | **Total** | **39** |

### Test Files

| # | File | Tests |
|:---:|---|:---:|
| 1 | `test_rfc_device_offline_status.py` | 1 |
| 2 | `test_rfc_direct_block.py` | 2 |
| 3 | `test_rfc_dynamic_static_cert_selector.py` | 1 |
| 4 | `test_rfc_factory_reset.py` | 4 |
| 5 | `test_rfc_feature_enable.py` | 1 |
| 6 | `test_rfc_feature_name_validation.py` | 1 |
| 7 | `test_rfc_initialization_failure.py` | 2 |
| 8 | `test_rfc_override_rfc_prop.py` | 2 |
| 9 | `test_rfc_setget_param.py` | 2 |
| 10 | `test_rfc_single_instance_run.py` | 1 |
| 11 | `test_rfc_static_cert_selector.py` | 1 |
| 12 | `test_rfc_tr181_setget_local_param.py` | 2 |
| 13 | `test_rfc_trigger_reboot.py` | 1 |
| 14 | `test_rfc_unknown_accountid.py` | 1 |
| 15 | `test_rfc_valid_accountid.py` | 2 |
| 16 | `test_rfc_webpa.py` | 2 |
| 17 | `test_rfc_xconf_communication.py` | 3 |
| 18 | `test_rfc_xconf_configsethash_time.py` | 3 |
| 19 | `test_rfc_xconf_reboot.py` | 2 |
| 20 | `test_rfc_xconf_request_params.py` | 1 |
| 21 | `test_rfc_xconf_rfc_data.py` | 3 |
| | **Total** | **38** |
