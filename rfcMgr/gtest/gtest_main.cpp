/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2018 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
*/

#include <string.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include <iostream>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <utime.h>
#include <sstream>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include <fcntl.h>
#include <cerrno>
#include <cstdarg>

#include "mtlsUtils.h"
#include "rfc_common.h"
#include "rfc_xconf_handler.h"
#include "tr181api.h"
#include "rfc_manager.h"
#include "xconf_handler.h"
#include <urlHelper.h>
#include "rfcapi.h"
#include "jsonhandler.h"
#include "tr181_store_writer.h"
#include "iarm_test_state.h"
#include "secure_wrapper_test.h"

using namespace std;
using namespace rfc;

namespace rfc {
    int term_event_handler(void);
}

#define TR181_LOCAL_STORE_FILE "/opt/secure/RFC/tr181localstore.ini"
#define RFCDEFAULTS_ETC_DIR "/etc/rfcdefaults/"
extern bool tr69hostif_http_server_ready;

/*
 * Controllable common_utilities mock used by RFC secure-debug gating L1 tests.
 */
extern "C" {
    void setDbgSrvUnlockedMock(bool enabled);
    unsigned int getDbgSrvUnlockedCallCountMock(void);
}

/* Defined by gtest/mocks/mock_curl.cpp */
extern long simulated_http_code;
extern CURLcode simulated_curl_result;
extern std::string simulated_response_body;

namespace {
struct RemoteFeatureIoFailure {
    bool directoryOpen = false;
    bool streamOpen = false;
    bool write = false;
    bool close = false;
    int error = EIO;
};

const RemoteFeatureIoFailure* remoteFeatureIoFailure = nullptr;
FILE* remoteFeatureStream = nullptr;
int remoteFeatureFd = -1;
}

extern "C" {
int __real_open(const char* path, int flags, ...);
FILE* __real_fdopen(int fd, const char* mode);
size_t __real_fwrite(const void* data, size_t size, size_t count, FILE* stream);
int __real_fclose(FILE* stream);

int __wrap_open(const char* path, int flags, ...)
{
    if (remoteFeatureIoFailure && remoteFeatureIoFailure->directoryOpen &&
        strcmp(path, DIRECTORY_PATH) == 0) {
        errno = EACCES;
        return -1;
    }
    bool needsMode = (flags & O_CREAT) != 0;
#ifdef O_TMPFILE
    needsMode = needsMode || (flags & O_TMPFILE) == O_TMPFILE;
#endif
    if (needsMode) {
        va_list args;
        va_start(args, flags);
        const mode_t mode = va_arg(args, mode_t);
        va_end(args);
        return __real_open(path, flags, mode);
    }
    return __real_open(path, flags);
}

FILE* __wrap_fdopen(int fd, const char* mode)
{
    if (remoteFeatureIoFailure) {
        remoteFeatureFd = fd;
        if (remoteFeatureIoFailure->streamOpen) {
            errno = EMFILE;
            return nullptr;
        }
        remoteFeatureStream = __real_fdopen(fd, mode);
        return remoteFeatureStream;
    }
    return __real_fdopen(fd, mode);
}

size_t __wrap_fwrite(const void* data, size_t size, size_t count, FILE* stream)
{
    if (remoteFeatureIoFailure && stream == remoteFeatureStream &&
        remoteFeatureIoFailure->write) {
        errno = remoteFeatureIoFailure->error;
        return 0;
    }
    return __real_fwrite(data, size, count, stream);
}

int __wrap_fclose(FILE* stream)
{
    const bool fail = remoteFeatureIoFailure && stream == remoteFeatureStream &&
                      remoteFeatureIoFailure->close;
    const int result = __real_fclose(stream);
    if (fail) {
        errno = remoteFeatureIoFailure->error;
        return EOF;
    }
    return result;
}
}



// Helper function to trim right whitespace or specific characters
std::string rtrim(const std::string &s) {
    size_t end = s.find_last_not_of(" \n\r\t\f\v");
    return (end == std::string::npos) ? "" : s.substr(0, end + 1);
}

// Function to read the entire content of a file into a std::string
std::string readFileContent(const std::string& filePath) {
    std::ifstream fileStream(filePath);
    if (fileStream) {
        std::ostringstream content;
        content << fileStream.rdbuf();
        fileStream.close();
        // Trim right to remove any trailing whitespace or newline characters
        return rtrim(content.str());
    }
    return "";  // Return empty string if file couldn't be opened
}

char xconfResp[] = R"({
    "featureControl": {
        "features": [
            {
                "name": "11",
                "enable": false,
                "effectiveImmediate": false,
                "configData": {
                    "Warrens": "Feature"
                },
                "featureInstance": "11"
            },
            {
                "name": "ARU",
                "enable": true,
                "effectiveImmediate": false,
                "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AutoReboot.Enable": "true",
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AutoReboot.UpTime": "29"
                },
                "featureInstance": "ARU:E_29"
            },
            {
                "name": "AccountId",
                "enable": true,
                "effectiveImmediate": true,
                "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID": "4123705941507160513"
                },
                "featureInstance": "AccountId"
            },
            {
                "name": "LSA",
                "enable": true,
                "effectiveImmediate": true,
                "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.LSA.AdCacheEnable": "True",
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.LSA.ByteRangeDownload": "True",
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.LSA.Enable": "True",
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.LSA.PSNUrl": "https://5df09-linear-test.v.fwmrm.net/scte/request?nw=384776&csid=linear_endpoint_x1&resp=scte-130&prof=linear_mvpd",
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.LSA.PlacementReqUrl": "https://5df09-linear-test.v.fwmrm.net/scte/request?nw=384776&csid=linear_endpoint_x1&resp=scte-130&prof=linear_mvpd",
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.LSA.ProgrammerEnable": "True"
                },
                "featureInstance": "LSA_End2End"
            },
            {
                "name": "SSHWhiteList",
                "enable": true,
                "effectiveImmediate": false,
                "configData": {},
                "featureInstance": "SSHWhiteList:E_N",
                "listType": "SSHWhiteList_ipList",
                "listSize": 44,
                "SSHWhiteList_ipList": [
                    "96.114.220.197",
                    "96.114.220.34",
                    "96.118.137.237"
                ]
            },
            {
                "name": "Telemetry_2_0_31099",
                "enable": true,
                "effectiveImmediate": true,
                "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.Telemetry.Enable": "true",
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.Telemetry.MTLS.Enable": "true",
                    "tr181.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.Telemetry.ConfigURL": "https://mockxconf/loguploader/getT2Settings",
                    "tr181.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.Telemetry.Version": "2.0.1"
                },
                "featureInstance": "Telemetry_2_0_31099"
            },
            {
		"name": "PartnerId",
		"enable": true,
	        "effectiveImmediate": true,
	        "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_Syndication.PartnerId": "comcast"
                },
	        "featureInstance": "PartnerId"	
	    },
	    {
                "name": "XconfURL",
                "enable": true,
                "effectiveImmediate": true,
                "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Bootstrap.XconfUrl": "https://mockxconf"
                },
                "featureInstance": "XconfURL"
            }            
        ]
    }
})";


char emptyXconfResp[] = R"({
    "featureControl": {
        "features": [
        {
	},
        {
           "name": "XconfURL" 
        },
        {
            "name": "PartnerId",
            "enable": true
        },
        {
            "name": "Telemetry_2_0_31099",
            "enable": true,
            "effectiveImmediate": true 
        } 
        ]
    }
})";

char configDataXconfResp[] = R"({
    "featureControl": {
        "features": [
        {
            "name": "ParterName",
            "enable": true,
            "effectiveImmediate": true
        }
        ]
    }
})";

char emptyFeaturesXconfResp[] = R"({
    "featureControl": {
    }
})";


// Mock XCONF response with Unknown AccountID 
char xconfRespUnknownAccountId[] = R"({
    "featureControl": {
        "configset-id": "090909",
        "configset-label": "default",
        "features": [
            {
                "name": "LSA",
                "effectiveImmediate": false,
                "enable": true,
                "configData": {
                    "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Bootstrap.OsClass": "default"
                },
                "featureInstance": "OsClass"
            },
            {
                "name": "AccountId",
                "enable": true,
                "effectiveImmediate": true,
                "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID": "Unknown"
                },
                "featureInstance": "AccountId"
            }
        ]
    }
})";

// Mock XCONF response with valid AccountID 
char xconfRespValidAccountId[] = R"({
    "featureControl": {
        "configset-id": "090909",
        "configset-label": "default",
        "features": [
            {
                "name": "AccountId",
                "enable": true,
                "effectiveImmediate": true,
                "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID": "1234567890000000001"
                },
                "featureInstance": "AccountId"
            }
        ]
    }
})";

char xconfRespInvalidFeatureName[] = R"({
    "featureControl": {
        "configset-id": "090909",
        "configset-label": "default",
        "features": [
            {
                "name": "AccountId@12#34",
                "enable": true,
                "effectiveImmediate": true,
                "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID": "1234567890000000001"
                },
                "featureInstance": "AccountId"
            }
        ]
    }
})";

char xconfRespInvalidFeatureConfigData[] = R"({
    "featureControl": {
        "features": [
            {
                "name": "RIX_RFC_#####BADINVALID#%$#@!",
                "configData": {
                    "tr181.Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.RDKRemoteDebugger.Enable": "false"
                },
                "effectiveImmediate": true,
                "enable": true,
                "featureInstance": "RIX_RFC_#####BADINVALID#%$#@!:E"
            }
        ]
    }
})";

char xconfRespEmptyFeatureName[] = R"({
    "featureControl": {
        "features": [
            {
                "name": ""
            }
        ]
    }
})";

std::string xconfResp64CharFeatureName =
    R"({"featureControl":{"features":[{"name":")" +
    std::string(RFC_MAX_LEN, 'A') +
    R"("}]}})";

char xconfRespFeatureInstanceEnableStates[] = R"({
    "featureControl": {
        "features": [
            {
                "name": "FeatureD",
                "enable": true,
                "effectiveImmediate": false,
                "configData": {},
                "featureInstance": "D"
            },
            {
                "name": "FeatureDN",
                "enable": false,
                "effectiveImmediate": false,
                "configData": {},
                "featureInstance": "D_N"
            },
            {
                "name": "FeatureE",
                "enable": true,
                "effectiveImmediate": false,
                "configData": {},
                "featureInstance": "E"
            },
            {
                "name": "FeatureEN",
                "enable": false,
                "effectiveImmediate": false,
                "configData": {},
                "featureInstance": "E_N"
            }
        ]
    }
})";

bool isDbgSrvUnlocked = false;

#ifdef LIBRDKCERTSELECTOR
TEST(rfcMgrTest, getMtlscertReturnsFailureForNullArguments) {
    MtlsAuth_t sec;
    rdkcertselector_h selector = &sec;

    EXPECT_EQ(getMtlscert(nullptr, &selector), MTLS_CERT_FETCH_FAILURE);
    EXPECT_EQ(getMtlscert(&sec, nullptr), MTLS_CERT_FETCH_FAILURE);
}

TEST(rfcMgrTest, getMtlscertReturnsFailureWhenCertificateFetchFails) {
    MtlsAuth_t sec;
    rdkcertselector_h selector = &sec;
    rdkcertselector_mock_reset();
    rdkcertselector_mock_set_get_cert(certselectorError, nullptr, nullptr);
    rdkcertselector_mock_set_free_result(nullptr);

    EXPECT_EQ(getMtlscert(&sec, &selector), MTLS_CERT_FETCH_FAILURE);
    EXPECT_EQ(selector, nullptr);
}

TEST(rfcMgrTest, getMtlscertHandlesSelectorFreeFailure) {
    MtlsAuth_t sec;
    rdkcertselector_h selector = &sec;
    rdkcertselector_mock_reset();
    rdkcertselector_mock_set_get_cert(certselectorError, nullptr, nullptr);
    rdkcertselector_mock_set_free_result(selector);

    EXPECT_EQ(getMtlscert(&sec, &selector), MTLS_CERT_FETCH_FAILURE);
    EXPECT_EQ(selector, &sec);
}

TEST(rfcMgrTest, getMtlscertReturnsFailureWhenCertificateUriIsMissing) {
    MtlsAuth_t sec;
    rdkcertselector_h selector = &sec;
    char password[] = "secret";
    rdkcertselector_mock_reset();
    rdkcertselector_mock_set_get_cert(certselectorOk, nullptr, password);
    rdkcertselector_mock_set_free_result(nullptr);

    EXPECT_EQ(getMtlscert(&sec, &selector), MTLS_CERT_FETCH_FAILURE);
}

TEST(rfcMgrTest, getMtlscertReturnsFailureWhenCertificatePasswordIsMissing) {
    MtlsAuth_t sec;
    rdkcertselector_h selector = &sec;
    char uri[] = "file:///tmp/client.p12";
    rdkcertselector_mock_reset();
    rdkcertselector_mock_set_get_cert(certselectorOk, uri, nullptr);
    rdkcertselector_mock_set_free_result(nullptr);

    EXPECT_EQ(getMtlscert(&sec, &selector), MTLS_CERT_FETCH_FAILURE);
}

TEST(rfcMgrTest, getMtlscertPopulatesCertificateAndClearsFileScheme) {
    MtlsAuth_t sec;
    rdkcertselector_h selector = &sec;
    char uri[] = "file:///tmp/client.p12";
    char password[] = "secret";
    memset(&sec, '\0', sizeof(MtlsAuth_t));
    rdkcertselector_mock_reset();
    rdkcertselector_mock_set_get_cert(certselectorOk, uri, password);

    EXPECT_EQ(getMtlscert(&sec, &selector), MTLS_CERT_FETCH_SUCCESS);
    EXPECT_STREQ(sec.cert_name, "/tmp/client.p12");
    EXPECT_STREQ(sec.key_pas, "secret");
    EXPECT_STREQ(sec.engine, "");
    EXPECT_STREQ(sec.cert_type, "P12");
}

TEST(rfcMgrTest, getMtlscertPopulatesEngineAndPreservesNonFileUri) {
    MtlsAuth_t sec;
    rdkcertselector_h selector = &sec;
    char uri[] = "/tmp/client.p12";
    char password[] = "secret";
    char engine[] = "pkcs11";
    memset(&sec, '\0', sizeof(MtlsAuth_t));
    rdkcertselector_mock_reset();
    rdkcertselector_mock_set_get_cert(certselectorOk, uri, password);
    rdkcertselector_mock_set_engine(engine);

    EXPECT_EQ(getMtlscert(&sec, &selector), MTLS_CERT_FETCH_SUCCESS);
    EXPECT_STREQ(sec.cert_name, "/tmp/client.p12");
    EXPECT_STREQ(sec.key_pas, "secret");
    EXPECT_STREQ(sec.engine, "pkcs11");
    EXPECT_STREQ(sec.cert_type, "P12");
}
#else
TEST(rfcMgrTest, getMtlscertReturnsFailureWhenCertificateIsUnavailable) {
    MtlsAuth_t sec;
    memset(&sec, '\0', sizeof(MtlsAuth_t));
    EXPECT_EQ(getMtlscert(&sec), MTLS_FAILURE);
}

TEST(rfcMgrTest, getMtlscertReturnsFailureForNullCertificate) {
    EXPECT_EQ(getMtlscert(nullptr), MTLS_FAILURE);
}
#endif

TEST(rfcMgrTest, readRFCParam) {
    int ret = -1;
    char data[RFC_VALUE_BUF_SIZE];

    ret = read_RFCProperty("RDKFirmwareUpgrader", "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.Airplay.Enable", data, sizeof(data));
    SWLOG_ERROR("read_RFCProperty() return Status %d\n", ret);
    
    EXPECT_NE(ret, -1);
}

TEST(rfcMgrTest, readRFCParam_nullkey) {
    int ret = -1;
    char data[RFC_VALUE_BUF_SIZE];

    ret = read_RFCProperty("RDKFirmwareUpgrader", "nullptr", data, 0);
    SWLOG_ERROR("read_RFCProperty() return Status %d\n", ret);

    EXPECT_EQ(ret, -1);
}

TEST(rfcMgrTest, checkSpecialChars) {
    std::string value = "hah$#aga";
    bool ret = CheckSpecialCharacters(value);
    EXPECT_EQ(ret, true);
    
    std::string value2 = "hah12aga";
    ret = CheckSpecialCharacters(value2);
    EXPECT_EQ(ret, false);
}

TEST(rfcMgrTest, stringCaseCompare) {
    std::string value = "unknown";
    std::string unknown_str = "Unknown";
    std::string unknown_str2 = "Unknown";
    bool ret = StringCaseCompare( value, unknown_str);
    EXPECT_EQ(ret, true);
    
    ret = StringCaseCompare( value, unknown_str2);
    EXPECT_EQ(ret, true);
}

TEST(rfcMgrTest, removeSubstring) {
    std::string key = "tr181.Device.Time.NTPServer1";
    RemoveSubstring(key, "tr181.");
    int ret = strcmp(key.c_str(), "Device.Time.NTPServer1");
    printf("key = %s, ret = %d", key.c_str(), ret);
    EXPECT_EQ(ret, 0);
}



TEST(rfcMgrTest, initializeRuntimeFeatureControlProcessor) {
    /* Create Object for Xconf Handler */
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();

    int reqStatus = FAILURE;

    /* Initialize xconf Hanlder */
    int result = rfcObj->InitializeRuntimeFeatureControlProcessor();
    if(result == FAILURE)
    {
        RDK_LOG(RDK_LOG_ERROR, LOG_RFCMGR,"[%s][%d] Xconf Initialization ...!!\n", __FUNCTION__,__LINE__);
    }
    delete rfcObj;
    EXPECT_NE(result, FAILURE);
}


TEST(rfcMgrTest, processRuntimeFeatureControlReq) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    int reqStatus = FAILURE;
    int result = rfcObj->InitializeRuntimeFeatureControlProcessor();
    if(result == FAILURE)
    {
        RDK_LOG(RDK_LOG_ERROR, LOG_RFCMGR,"[%s][%d] Xconf Initialization ...!!\n", __FUNCTION__,__LINE__);
        delete rfcObj;
    } else {
        result = rfcObj->ProcessRuntimeFeatureControlReq();
        delete rfcObj;
    }
}


TEST(rfcMgrTest, isNewFirmwareFirstRequest) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool ret = rfcObj->IsNewFirmwareFirstRequest();
    delete rfcObj;
    EXPECT_EQ(ret, true);
}

TEST(rfcMgrTest, getLastProcessedFirmware) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::string boot_strap_xconf_url;
    rfcObj->WriteFile(".version", "TEMP_VERSION");
    
    bool ret = rfcObj->GetLastProcessedFirmware(RFC_LAST_VERSION);
    delete rfcObj;
    EXPECT_EQ(ret, 0);
}

TEST(rfcMgrTest, getAccountID) {
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", "TestAccount", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->GetAccountID();
    EXPECT_EQ(rfcObj->_accountId, "TestAccount");
    delete rfcObj;
}

TEST(rfcMgrTest, getPartnerID) {
    // File path
    std::string filePath = PARTNER_ID_FILE;

    // Open file in write mode
    std::ofstream fileStream(filePath);
    if (fileStream.is_open()) {
        // Write the string to the file
        fileStream << "xglobal";

        // Close the file stream
        fileStream.close();
        std::cout << "String written successfully." << std::endl;
    } else {
        std::cout << "Error opening file." << std::endl;
    }
    
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    
    int result = rfcObj->InitializeRuntimeFeatureControlProcessor();
    if(result == FAILURE)
    {
        RDK_LOG(RDK_LOG_ERROR, LOG_RFCMGR,"[%s][%d] Xconf Initialization ...!!\n", __FUNCTION__,__LINE__);
    }
    
    rfcObj->GetRFCPartnerID();
    EXPECT_EQ(rfcObj->_partnerId, "xglobal");
    delete rfcObj;
    
    // Try to delete the file
    if (remove(filePath.c_str()) != 0) {
        perror("Error deleting file");
    } else {
        std::cout << "File successfully deleted." << std::endl;
    }
}

class RuntimeFeaturePropertiesTest : public ::testing::Test {
protected:
    struct SavedFile {
        std::string path;
        bool existed;
        std::string content;
    };

    void SetUp() override
    {
        for (const char* path : {"/tmp/device.properties",
                                 "/opt/secure/RFC/tr181store.ini",
                                 "/tmp/.tr69hostif_http_server_ready"}) {
            SaveFile(path);
        }
        if (access("/tmp/.tr69hostif_http_server_ready", F_OK) == 0) {
            ASSERT_EQ(0, std::remove("/tmp/.tr69hostif_http_server_ready"));
        }
    }

    void TearDown() override
    {
        for (const SavedFile& saved : savedFiles_) {
            if (saved.existed) {
                std::ofstream file(saved.path, std::ios::binary | std::ios::trunc);
                EXPECT_TRUE(file.is_open()) << saved.path;
                file << saved.content;
                file.close();
                EXPECT_FALSE(file.fail()) << saved.path;
            } else if (access(saved.path.c_str(), F_OK) == 0) {
                EXPECT_EQ(0, std::remove(saved.path.c_str())) << saved.path;
            }
        }
    }

    std::vector<SavedFile> savedFiles_;

    void SaveFile(const char* path)
    {
        std::ifstream file(path, std::ios::binary);
        bool existed = file.is_open();
        std::ostringstream content;
        if (existed) {
            content << file.rdbuf();
        }
        savedFiles_.push_back({path, existed, content.str()});
    }
};

TEST_F(RuntimeFeaturePropertiesTest, ReadsPartnerNameWhenWhoamiIsEnabled)
{
    writeToTr181storeFile("WHOAMI_SUPPORT", "true", "/tmp/device.properties", Plain);
    writeToTr181storeFile(RFC_PARTNERNAME_KEY_STR, "test-partner",
                         "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor processor;
    ASSERT_TRUE(processor.checkWhoamiSupport());
    char partnerName[1024] = {0};
    ASSERT_EQ(READ_RFC_SUCCESS,
              read_RFCProperty("PartnerName", RFC_PARTNERNAME_KEY_STR,
                               partnerName, sizeof(partnerName)));
    ASSERT_STREQ("test-partner", partnerName);
    processor._partnerId = "old-partner";

    processor.GetRFCPartnerID();

    EXPECT_EQ("test-partner", processor._partnerId);
}

TEST_F(RuntimeFeaturePropertiesTest, UnknownAccountDoesNotRetryWhenWhoamiEnabled)
{
    writeToTr181storeFile("WHOAMI_SUPPORT", "true", "/tmp/device.properties", Plain);
    RuntimeFeatureControlProcessor processor;
    ASSERT_TRUE(processor.checkWhoamiSupport());
    processor.rfc_state = Init;
    processor._RFCKeyAndValueMap[RFC_ACCOUNT_ID_KEY_STR] = "Unknown";
    processor._accountId = "unknown";
    processor._valid_accountId = "previous-account";

    processor.GetValidAccountId();

    EXPECT_EQ("unknown", processor._valid_accountId);
    EXPECT_EQ("unknown", processor._accountId);
    EXPECT_EQ(Init, processor.rfc_state);
}

TEST_F(RuntimeFeaturePropertiesTest, UnknownAccountRetriesWhenWhoamiDisabled)
{
    writeToTr181storeFile("WHOAMI_SUPPORT", "false", "/tmp/device.properties", Plain);
    RuntimeFeatureControlProcessor processor;
    ASSERT_FALSE(processor.checkWhoamiSupport());
    processor.rfc_state = Init;
    processor._RFCKeyAndValueMap[RFC_ACCOUNT_ID_KEY_STR] = "Unknown";
    processor._accountId = "UNKNOWN";
    processor._valid_accountId = "previous-account";

    processor.GetValidAccountId();

    EXPECT_EQ("UNKNOWN", processor._valid_accountId);
    EXPECT_EQ("UNKNOWN", processor._accountId);
    EXPECT_EQ(Redo_With_Valid_Data, processor.rfc_state);
}

TEST_F(RuntimeFeaturePropertiesTest, PartnerIdWithSpecialCharactersIsRejected)
{
    RuntimeFeatureControlProcessor processor;
    processor.rfc_state = Init;
    processor._RFCKeyAndValueMap[RFC_PARTNER_ID_KEY_STR] = "invalid@partner";
    processor._partner_id = "existingpartner";
    processor._valid_partnerId = "previouspartner";

    processor.GetValidPartnerId();

    EXPECT_EQ("existingpartner", processor._partner_id);
    EXPECT_EQ("previouspartner", processor._valid_partnerId);
    EXPECT_EQ(Init, processor.rfc_state);
}

TEST_F(RuntimeFeaturePropertiesTest, UnknownPartnerResponsePreservesKnownPartner)
{
    RuntimeFeatureControlProcessor processor;
    processor.rfc_state = Init;
    processor._RFCKeyAndValueMap[RFC_PARTNER_ID_KEY_STR] = "Unknown";
    processor._partner_id = "existingpartner";
    processor._valid_partnerId = "previouspartner";

    processor.GetValidPartnerId();

    EXPECT_EQ("existingpartner", processor._partner_id);
    EXPECT_EQ("Unknown", processor._valid_partnerId);
    EXPECT_EQ(Init, processor.rfc_state);
}

TEST_F(RuntimeFeaturePropertiesTest, UnknownPartnerDoesNotRetryWhenWhoamiEnabled)
{
    writeToTr181storeFile("WHOAMI_SUPPORT", "true", "/tmp/device.properties", Plain);
    RuntimeFeatureControlProcessor processor;
    ASSERT_TRUE(processor.checkWhoamiSupport());
    processor.rfc_state = Init;
    processor._RFCKeyAndValueMap[RFC_PARTNER_ID_KEY_STR] = "Unknown";
    processor._partner_id = "unknown";
    processor._valid_partnerId = "previouspartner";

    processor.GetValidPartnerId();

    EXPECT_EQ("unknown", processor._partner_id);
    EXPECT_EQ("unknown", processor._valid_partnerId);
    EXPECT_EQ(Init, processor.rfc_state);
}

TEST_F(RuntimeFeaturePropertiesTest, UnknownPartnerRetriesWhenWhoamiDisabled)
{
    writeToTr181storeFile("WHOAMI_SUPPORT", "false", "/tmp/device.properties", Plain);
    RuntimeFeatureControlProcessor processor;
    ASSERT_FALSE(processor.checkWhoamiSupport());
    processor.rfc_state = Init;
    processor._RFCKeyAndValueMap[RFC_PARTNER_ID_KEY_STR] = "Unknown";
    processor._partner_id = "UNKNOWN";
    processor._valid_partnerId = "previouspartner";

    processor.GetValidPartnerId();

    EXPECT_EQ("UNKNOWN", processor._partner_id);
    EXPECT_EQ("UNKNOWN", processor._valid_partnerId);
    EXPECT_EQ(Redo_With_Valid_Data, processor.rfc_state);
}

TEST(rfcMgrTest, getExperience) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->GetExperience();
    EXPECT_EQ(rfcObj->_experience, "X1");
    delete rfcObj;
}

TEST(rfcMgrTest, getServURL) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    int ret = rfcObj->GetServURL(RFC_PROPERTIES_FILE);
    std::cout << "_xconf_server_url = " << rfcObj->_xconf_server_url << std::endl;
    EXPECT_EQ(ret, SUCCESS);
    delete rfcObj;
}

TEST(rfcMgrTest, getBootstrapXconfUrl) {
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Bootstrap.XconfUrl", "https://mockxconf", "/opt/secure/RFC/bootstrap.ini", Quoted);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::string boot_strap_xconf_url;
    int ret = rfcObj->GetBootstrapXconfUrl(boot_strap_xconf_url);
    std::cout << "boot_strap_xconf_url = " << boot_strap_xconf_url << std::endl;
    EXPECT_EQ(boot_strap_xconf_url, "https://mockxconf");
    EXPECT_EQ(ret, 0);
    delete rfcObj;
}

TEST(rfcMgrTest, checkBootstrap) {
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Bootstrap.XconfUrl", "https://mockxconf", "/opt/secure/RFC/bootstrap.ini", Quoted);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool is_Bootstrap = rfcObj->checkBootstrap(BS_STORE_FILENAME, "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Bootstrap.XconfUrl");
    
    EXPECT_EQ(is_Bootstrap, true);
    delete rfcObj;
}

TEST(rfcMgrTest, isXconfSelectorSlotProd) {
    writeToTr181storeFile(XCONF_SELECTOR_KEY_STR, "prod", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool ret = rfcObj->isXconfSelectorSlotProd();
    
    EXPECT_EQ(ret, true);
    delete rfcObj;
    
}

TEST(rfcMgrTest, getStoredHashAndTimeUnknownPartner) {
    RuntimeFeatureControlProcessor processor;
    processor._last_firmware = "old-firmware";
    processor._firmware_version = "new-firmware";
    processor._partner_id = "Unknown";
    processor._accountId = "valid-account";
    std::string hashValue = "previous-hash";
    std::string timeValue = "123";

    processor.GetStoredHashAndTime(hashValue, timeValue);

    EXPECT_EQ("OVERRIDE_HASH", hashValue);
    EXPECT_EQ("0", timeValue);
}

TEST(rfcMgrTest, getStoredHashAndTimeUnknownAccount) {
    RuntimeFeatureControlProcessor processor;
    processor._last_firmware = "old-firmware";
    processor._firmware_version = "new-firmware";
    processor._partner_id = "valid-partner";
    processor._accountId = "Unknown";
    std::string hashValue = "previous-hash";
    std::string timeValue = "123";

    processor.GetStoredHashAndTime(hashValue, timeValue);

    EXPECT_EQ("OVERRIDE_HASH", hashValue);
    EXPECT_EQ("0", timeValue);
}

TEST(rfcMgrTest, getStoredHashAndTime) {
    writeToTr181storeFile(RFC_CONFIG_SET_HASH, "TestConfigSetHash", "/opt/secure/RFC/tr181store.ini", Quoted);
    writeToTr181storeFile(RFC_CONFIG_SET_TIME, "TestConfigSetTime", "/opt/secure/RFC/tr181store.ini", Quoted);

    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::string hashValue;
    std::string valueTime;
    rfcObj->GetStoredHashAndTime(hashValue, valueTime);
    std::cout << "hashValue = " << hashValue << " valueTime = " << valueTime << std::endl;
    EXPECT_EQ(hashValue ,"TestConfigSetHash");
    delete rfcObj;
}

TEST(rfcMgrTest, retrieveHashAndTimeFromPreviousDataSet) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::string hashValue;
    std::string valueTime;
    rfcObj->RetrieveHashAndTimeFromPreviousDataSet(hashValue, valueTime);
    std::cout << "hashValue = " << hashValue << " valueTime = " << valueTime << std::endl;
    EXPECT_EQ(hashValue ,"TestConfigSetHash");
    EXPECT_EQ(valueTime ,"TestConfigSetTime");
    delete rfcObj;
}

TEST(rfcMgrTest, preProcessJsonResponseLocalSelectorFinishes) {
    RuntimeFeatureControlProcessor processor;
    processor.rfc_state = Init;
    processor._is_first_request = false;
    processor.rfcSelectOpt = "local";

    processor.PreProcessJsonResponse(xconfResp);

    EXPECT_EQ(Finish, processor.rfc_state);
}

TEST(rfcMgrTest, preProcessJsonResponse) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->rfc_state = Init;
    rfcObj->_is_first_request = true;
    rfcObj->rfcSelectOpt = "local";
    rfcObj->PreProcessJsonResponse(xconfResp);
    EXPECT_EQ(rfcObj->_valid_accountId ,"4123705941507160513");
    delete rfcObj;
}

TEST(rfcMgrTest, processJsonResponse) {
    
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->ProcessJsonResponse(xconfResp);
    delete rfcObj;
    
    // Read content from the file
    std::string actualContent = readFileContent("/opt/secure/RFC/rfcFeature.list");

    EXPECT_EQ(actualContent, "11=false,ARU:E_29=true,AccountId=true,LSA_End2End=true,SSHWhiteList:E_N=true,Telemetry_2_0_31099=true,PartnerId=true,XconfURL=true,");
    
}

TEST(rfcMgrTest, processJsonResponseRejectsMalformedJson) {
    char malformedResponse[] = "{\"featureControl\":";
    RuntimeFeatureControlProcessor processor;

    EXPECT_EQ(FAILURE, processor.ProcessJsonResponse(malformedResponse));
}

TEST(rfcMgrTest, processJsonResponse_FeatureInstanceEnableStates) {
    RuntimeFeatureControlProcessor rfcObj;
    ASSERT_EQ(rfcObj.ProcessJsonResponse(xconfRespFeatureInstanceEnableStates), SUCCESS);

    EXPECT_EQ(readFileContent("/opt/secure/RFC/rfcFeature.list"), "D=true,D_N=false,E=true,E_N=false,");
}

TEST(rfcMgrTest, getRuntimeFeatureControlJSON) {
    JSON *pJson = ParseJsonStr(xconfResp);
    if(pJson)
    {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        JSON *features = rfcObj->GetRuntimeFeatureControlJSON(pJson);
        EXPECT_NE(features, nullptr);
        delete rfcObj;
    }
}

TEST(rfcMgrTest, notifyTelemetry2RemoteFeatures) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->NotifyTelemetry2RemoteFeatures("/opt/secure/RFC/rfcFeature.list", "ACTIVE");
    delete rfcObj;
}

TEST(rfcMgrTest, writeFileOpenFailureLogsError) {
    RuntimeFeatureControlProcessor processor;
    ::testing::internal::CaptureStdout();

    processor.WriteFile(".", "test-data");

    const std::string output = ::testing::internal::GetCapturedStdout();
    EXPECT_NE(std::string::npos, output.find(
        std::string("Unable to open file[") + DIRECTORY_PATH + ".]"));
}

TEST(rfcMgrTest, writeFile) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::string boot_strap_xconf_url;
    rfcObj->WriteFile(".version", "TEMP_VERSION");

    // Read content from the file
    std::string actualContent = readFileContent("/opt/secure/RFC/.version");

    // Check if the content of the file is equal to "TEMP_VERSION"
    EXPECT_EQ(actualContent, "TEMP_VERSION");
    delete rfcObj;
}

TEST(rfcMgrTest, writeRemoteFeatureCntrlFileDoesNotFollowSymlink) {
    RuntimeFeatureControlProcessor processor;
    RuntimeFeatureControlProcessor::RuntimeFeatureControlObject feature;
    feature.name = "Feature";
    feature.enable = true;
    feature.effectiveImmediate = true;

    const std::string symlinkPath = "/opt/secure/RFC/.RFC_Feature.ini";
    const std::string symlinkTarget = "/tmp/rfc_security_symlink_target";
    std::remove(symlinkPath.c_str());
    std::remove(symlinkTarget.c_str());
    std::ofstream symlinkTargetFile(symlinkTarget);
    ASSERT_TRUE(symlinkTargetFile.is_open());
    symlinkTargetFile << "unchanged";
    symlinkTargetFile.close();
    ASSERT_EQ(symlink(symlinkTarget.c_str(), symlinkPath.c_str()), 0);

    processor.writeRemoteFeatureCntrlFile(".RFC_Feature.ini", &feature);
    EXPECT_EQ(readFileContent(symlinkTarget), "unchanged");

    std::remove(symlinkPath.c_str());
    std::remove(symlinkTarget.c_str());
}

TEST(rfcMgrTest, writeRemoteFeatureCntrlFileAppendsExportLines) {
    RuntimeFeatureControlProcessor processor;
    RuntimeFeatureControlProcessor::RuntimeFeatureControlObject feature;
    feature.name = "Feature";
    feature.enable = true;
    feature.effectiveImmediate = false;

    const std::string filePath = "/opt/secure/RFC/.RFC_Feature.ini";
    std::remove(filePath.c_str());
    std::ofstream existing(filePath);
    ASSERT_TRUE(existing.is_open());
    existing << "existing content\n";
    existing.close();

    processor.writeRemoteFeatureCntrlFile(".RFC_Feature.ini", &feature);

    EXPECT_EQ(readFileContent(filePath),
              "existing content\n"
              "export RFC_ENABLE_Feature=true\n"
              "export RFC_Feature_effectiveImmediate=false");
    std::remove(filePath.c_str());
}

class RemoteFeatureWriteFailureTest :
    public RuntimeFeaturePropertiesTest,
    public ::testing::WithParamInterface<RemoteFeatureIoFailure> {
protected:
    void SetUp() override
    {
        ASSERT_NO_FATAL_FAILURE(RuntimeFeaturePropertiesTest::SetUp());
        SaveFile(filePath_);
    }

    void TearDown() override
    {
        remoteFeatureIoFailure = nullptr;
        remoteFeatureStream = nullptr;
        remoteFeatureFd = -1;
        RuntimeFeaturePropertiesTest::TearDown();
    }

    const char* filePath_ = "/opt/secure/RFC/.RFC_WriteFailureTest.ini";
};

TEST_P(RemoteFeatureWriteFailureTest, LogsFailureAndClosesDescriptor)
{
    RuntimeFeatureControlProcessor processor;
    RuntimeFeatureControlProcessor::RuntimeFeatureControlObject feature;
    feature.name = "WriteFailureTest";
    feature.enable = true;
    feature.effectiveImmediate = false;
    const RemoteFeatureIoFailure& failure = GetParam();

    ::testing::internal::CaptureStdout();
    remoteFeatureIoFailure = &failure;
    processor.writeRemoteFeatureCntrlFile(".RFC_WriteFailureTest.ini", &feature);
    remoteFeatureIoFailure = nullptr;
    const std::string output = ::testing::internal::GetCapturedStdout();

    if (failure.directoryOpen) {
        EXPECT_NE(std::string::npos, output.find("Failed to open RFC directory:"));
        EXPECT_EQ(-1, remoteFeatureFd);
    } else {
        EXPECT_NE(std::string::npos, output.find(failure.streamOpen ?
                  "Unable to create RFC file stream:" : "Failed writing RFC file:"));
        if (!failure.streamOpen) {
            const int expectedError = failure.error != 0 ? failure.error : EIO;
            EXPECT_NE(std::string::npos, output.find(
                "(errno=" + std::to_string(expectedError) + ")"));
        }
        ASSERT_GE(remoteFeatureFd, 0);
        errno = 0;
        const int descriptorFlags = fcntl(remoteFeatureFd, F_GETFD);
        const int descriptorError = errno;
        EXPECT_EQ(-1, descriptorFlags);
        EXPECT_EQ(EBADF, descriptorError);
    }
    EXPECT_EQ(std::string::npos, output.find("written successfully"));
}

INSTANTIATE_TEST_SUITE_P(
    IoErrors, RemoteFeatureWriteFailureTest,
    ::testing::Values(
        RemoteFeatureIoFailure{true, false, false, false, EACCES},
        RemoteFeatureIoFailure{false, true, false, false, EMFILE},
        RemoteFeatureIoFailure{false, false, true, false, ENOSPC},
        RemoteFeatureIoFailure{false, false, true, false, 0},
        RemoteFeatureIoFailure{false, false, false, true, ENOSPC},
        RemoteFeatureIoFailure{false, false, false, true, 0},
        RemoteFeatureIoFailure{false, false, true, true, ENOSPC}));

TEST(rfcMgrTest, getJsonRpc) {
    DownloadData DwnLoc;
    char post_data[] = "{\"jsonrpc\":\"2.0\",\"id\":\"3\",\"method\":\"org.rdk.AuthService.getExperience\", \"params\":{}}";
    if( allocDowndLoadDataMem( &DwnLoc, DEFAULT_DL_ALLOC ) == 0 )
    {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        rfcObj->getJsonRpc( post_data, &DwnLoc );
        delete rfcObj;
    }
}

// Function to check if a file exists
bool fileExists(const std::string& filePath) {
    std::ifstream fileStream(filePath);
    return fileStream.good();
}

TEST(rfcMgrTest, cleanAllFile) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->WriteFile(".RFC_VAR1", "var1");
    rfcObj->WriteFile("rfcVariable.ini", "varFile");
    
    bool doesExist = fileExists("/opt/secure/RFC/.RFC_VAR1");
    EXPECT_EQ(doesExist, true);
    doesExist = fileExists(VARIABLEFILE);
    EXPECT_EQ(doesExist, true);
    
    rfcObj->cleanAllFile();
    
    doesExist = fileExists("/opt/secure/RFC/.RFC_VAR1");
    EXPECT_EQ(doesExist, false);
    doesExist = fileExists(VARIABLEFILE);
    EXPECT_EQ(doesExist, false);
    
}

TEST(rfcMgrTest, checkWhoamiSupport) {
    writeToTr181storeFile("WHOAMI_SUPPORT", "true", "/tmp/device.properties", Plain);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool result = rfcObj->checkWhoamiSupport();
    delete rfcObj;
    EXPECT_EQ(result, true);
}

TEST(rfcMgrTest, isMaintenanceEnabled) {
    writeToTr181storeFile("ENABLE_MAINTENANCE", "true", "/tmp/device.properties", Plain);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool result = rfcObj->isMaintenanceEnabled();
    delete rfcObj;
    EXPECT_EQ(result, true);
}

TEST(rfcMgrTest, GetOsClass) {
    writeToTr181storeFile("WHOAMI_SUPPORT", "true", "/tmp/device.properties", Plain);
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Bootstrap.OsClass", "TestOsClass", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->GetOsClass();
    EXPECT_EQ(rfcObj->_osclass, "TestOsClass");
    delete rfcObj;
}

TEST(rfcMgrTest, NotifyTelemetry2Value) {
    string xconf_server_url = "https://mockxconf/featureControl/getSettings";
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->NotifyTelemetry2Value("SYST_INFO_RFC_XconflocalURL", xconf_server_url.c_str());
    delete rfcObj;
}

TEST(rfcMgrTest, GetValidPartnerId) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->rfc_state = Init;
    rfcObj->_is_first_request = true;
    rfcObj->PreProcessJsonResponse(xconfResp);
    rfcObj->GetValidPartnerId();
    EXPECT_EQ(rfcObj->_partner_id, "comcast");
    delete rfcObj;
}

TEST(rfcMgrTest, CreateXconfHTTPUrl) {
    writeToTr181storeFile("WHOAMI_SUPPORT", "true", "/tmp/device.properties", Plain);
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Bootstrap.OsClass", "TestOs Class", "/opt/secure/RFC/tr181store.ini", Quoted);
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", "4123705941507160514", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->_RFCKeyAndValueMap[RFC_PARTNER_ID_KEY_STR] = "sky"; 
    rfcObj->_RFCKeyAndValueMap[XCONF_URL_KEY_STR] = "https://mockxconfserver";
    rfcObj->PreProcessJsonResponse(xconfResp);
    rfcObj->GetValidPartnerId();
    rfcObj->GetOsClass();
    rfcObj->GetAccountID();
    rfcObj->GetXconfSelect();
    std::stringstream url = rfcObj->CreateXconfHTTPUrl();
    EXPECT_EQ(url.str(), "https://mockxconfserver?estbMacAddress=&firmwareVersion=&env=&model=&manufacturer=&controllerId=2504&channelMapId=2345&VodId=15660&partnerId=sky&osClass=TestOs%20Class&accountId=4123705941507160514&Experience=&version=2");  
    delete rfcObj;
}

TEST(rfcMgrTest, isConfigValueChange) {
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.Telemetry.Enable", "false", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::string name = "rfc";
    std::string newKey = "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.Telemetry.Enable";
    std::string newValue = "true";
    std::string currentValue = "false";
    bool result = rfcObj->isConfigValueChange(name, newKey, newValue, currentValue);
    EXPECT_EQ(result, true);
    delete rfcObj;
}

TEST(rfcMgrTest, CreateConfigDataValueMap) {
    JSON *pJson = ParseJsonStr(xconfResp);
    if(pJson)
    {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        JSON *features = rfcObj->GetRuntimeFeatureControlJSON(pJson);
	if(features)
	{
           rfcObj->CreateConfigDataValueMap(features);
	}
        EXPECT_EQ(rfcObj->_RFCKeyAndValueMap.size(), 16);
        delete rfcObj;
    }	
}

TEST(rfcMgrTest, CreateConfigDataValueMapRejectsInvalidFeatureNames) {
    JSON *pJson = ParseJsonStr(xconfRespInvalidFeatureConfigData);
    ASSERT_NE(nullptr, pJson);

    RuntimeFeatureControlProcessor processor;
    JSON *features = processor.GetRuntimeFeatureControlJSON(pJson);
    ASSERT_NE(nullptr, features);
    processor.CreateConfigDataValueMap(features);

    EXPECT_TRUE(processor._RFCKeyAndValueMap.empty());
    EXPECT_EQ(0u, processor._RFCKeyAndValueMap.count(
        "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.RDKRemoteDebugger.Enable"));

    FreeJson(pJson);
}

TEST(rfcMgrTest, IsDirectBlocked) {
    remove(DIRECT_BLOCK_FILENAME);
    write_on_file(DIRECT_BLOCK_FILENAME, "currenttime");
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool result = rfcObj->IsDirectBlocked();
    EXPECT_EQ(result, true);
    delete rfcObj;
    remove(DIRECT_BLOCK_FILENAME);
}

TEST(rfcMgrTest, IsDirectBlockedWithoutMarker) {
    remove(DIRECT_BLOCK_FILENAME);
    RuntimeFeatureControlProcessor rfcObj;

    EXPECT_FALSE(rfcObj.IsDirectBlocked());
}

TEST(rfcMgrTest, IsDirectBlockedAfterMarkerExpires) {
    remove(DIRECT_BLOCK_FILENAME);
    write_on_file(DIRECT_BLOCK_FILENAME, "expired");

    struct utimbuf markerTimes;
    markerTimes.actime = std::time(nullptr) - 86401;
    markerTimes.modtime = markerTimes.actime;
    ASSERT_EQ(utime(DIRECT_BLOCK_FILENAME, &markerTimes), 0);

    RuntimeFeatureControlProcessor rfcObj;
    EXPECT_FALSE(rfcObj.IsDirectBlocked());
    EXPECT_FALSE(std::ifstream(DIRECT_BLOCK_FILENAME).good());
}

#if !defined(RDKB_SUPPORT)
class IsDirectBlockedRemovalFailureTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        ASSERT_EQ(0, mkdir(DIRECT_BLOCK_FILENAME, 0755));
        markerCreated_ = true;
    }

    void TearDown() override
    {
        if (markerCreated_) {
            EXPECT_EQ(0, std::remove(childPath_.c_str()));
            EXPECT_EQ(0, rmdir(DIRECT_BLOCK_FILENAME));
        }
    }

    const std::string childPath_ = std::string(DIRECT_BLOCK_FILENAME) + "/marker";
    bool markerCreated_ = false;
};

TEST_F(IsDirectBlockedRemovalFailureTest, AllowsDirectWhenExpiredMarkerCannotBeRemoved) {
    {
        std::ofstream child(childPath_);
        ASSERT_TRUE(child.is_open());
        child << "keep directory non-empty";
        child.close();
        ASSERT_FALSE(child.fail());
    }

    struct utimbuf markerTimes;
    markerTimes.actime = std::time(nullptr) - 86401;
    markerTimes.modtime = markerTimes.actime;
    ASSERT_EQ(0, utime(DIRECT_BLOCK_FILENAME, &markerTimes));

    RuntimeFeatureControlProcessor processor;
    EXPECT_FALSE(processor.IsDirectBlocked());

    struct stat markerStat;
    ASSERT_EQ(0, stat(DIRECT_BLOCK_FILENAME, &markerStat));
    EXPECT_TRUE(S_ISDIR(markerStat.st_mode));
    EXPECT_TRUE(std::ifstream(childPath_).good());
}
#endif

TEST(rfcMgrTest, getRFCName) {
    JSON *pJson = ParseJsonStr(xconfResp);
    if (pJson) {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        JSON *features = rfcObj->GetRuntimeFeatureControlJSON(pJson);

        if (features) {
            int numFeatures = GetJsonArraySize(features);

            if (numFeatures) {
                JSON* feature = GetJsonArrayItem(features, 1);
                RuntimeFeatureControlProcessor::RuntimeFeatureControlObject *rfccObj = new RuntimeFeatureControlProcessor::RuntimeFeatureControlObject;

                int result = rfcObj->getRFCName(feature, rfccObj);
                EXPECT_EQ(rfccObj->name, "ARU");
		EXPECT_EQ(result, SUCCESS);

                delete rfccObj;
            }
        }

        delete rfcObj;
    }
}

TEST(rfcMgrTest, getRFCNameRejectsInvalidCharacters) {
    JSON *pJson = ParseJsonStr(xconfRespInvalidFeatureName);
    ASSERT_NE(nullptr, pJson);

    RuntimeFeatureControlProcessor processor;
    JSON *features = processor.GetRuntimeFeatureControlJSON(pJson);
    ASSERT_NE(nullptr, features);
    ASSERT_EQ(1, GetJsonArraySize(features));

    JSON *feature = GetJsonArrayItem(features, 0);
    ASSERT_NE(nullptr, feature);

    RuntimeFeatureControlProcessor::RuntimeFeatureControlObject rfcObj;
    EXPECT_EQ(FAILURE, processor.getRFCName(feature, &rfcObj));
    EXPECT_TRUE(rfcObj.name.empty());

    FreeJson(pJson);
}

TEST(rfcMgrTest, getRFCNameRejectsEmptyName) {
    JSON *pJson = ParseJsonStr(xconfRespEmptyFeatureName);
    ASSERT_NE(nullptr, pJson);

    RuntimeFeatureControlProcessor processor;
    JSON *features = processor.GetRuntimeFeatureControlJSON(pJson);
    ASSERT_NE(nullptr, features);
    ASSERT_EQ(1, GetJsonArraySize(features));

    JSON *feature = GetJsonArrayItem(features, 0);
    ASSERT_NE(nullptr, feature);

    RuntimeFeatureControlProcessor::RuntimeFeatureControlObject rfcObj;
    EXPECT_EQ(FAILURE, processor.getRFCName(feature, &rfcObj));
    EXPECT_TRUE(rfcObj.name.empty());

    FreeJson(pJson);
}

TEST(rfcMgrTest, getRFCNameAccepts63CharacterName) {
    std::string name(RFC_MAX_LEN - 1, 'A');
    std::string featureJson = "{\"name\":\"" + name + "\"}";
    JSON *feature = ParseJsonStr(&featureJson[0]);
    ASSERT_NE(nullptr, feature);

    RuntimeFeatureControlProcessor processor;
    RuntimeFeatureControlProcessor::RuntimeFeatureControlObject rfcObj;
    EXPECT_EQ(SUCCESS, processor.getRFCName(feature, &rfcObj));
    EXPECT_EQ(name, rfcObj.name);

    FreeJson(feature);
}

TEST(rfcMgrTest, getRFCNameRejects64CharacterName) {
    RuntimeFeatureControlProcessor processor;
    std::string response = xconfResp64CharFeatureName;
    JSON *pJson = ParseJsonStr(&response[0]);
    ASSERT_NE(nullptr, pJson);

    JSON *features = processor.GetRuntimeFeatureControlJSON(pJson);
    ASSERT_NE(nullptr, features);
    ASSERT_EQ(1, GetJsonArraySize(features));

    JSON *feature = GetJsonArrayItem(features, 0);
    ASSERT_NE(nullptr, feature);

    RuntimeFeatureControlProcessor::RuntimeFeatureControlObject rfcObj;
    EXPECT_EQ(FAILURE, processor.getRFCName(feature, &rfcObj));
    EXPECT_TRUE(rfcObj.name.empty());

    FreeJson(pJson);
}

TEST(rfcMgrTest, getFeatureInstance) {
    JSON *pJson = ParseJsonStr(xconfResp);
    if (pJson) {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        JSON *features = rfcObj->GetRuntimeFeatureControlJSON(pJson);

        if (features) {
            int numFeatures = GetJsonArraySize(features);

            if (numFeatures) {
                JSON* feature = GetJsonArrayItem(features, 1);
                RuntimeFeatureControlProcessor::RuntimeFeatureControlObject *rfccObj = new RuntimeFeatureControlProcessor::RuntimeFeatureControlObject;

                int result = rfcObj->getFeatureInstance(feature, rfccObj);
                EXPECT_EQ(rfccObj->featureInstance, "ARU:E_29");
		EXPECT_EQ(result, SUCCESS);

                delete rfccObj;
            }
        }

        delete rfcObj;
    }
}

TEST(rfcMgrTest, getRFCEnableParam) {
    JSON *pJson = ParseJsonStr(xconfResp);
    if (pJson) {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        JSON *features = rfcObj->GetRuntimeFeatureControlJSON(pJson);

        if (features) {
            int numFeatures = GetJsonArraySize(features);

            if (numFeatures) {
                JSON* feature = GetJsonArrayItem(features, 1);
                RuntimeFeatureControlProcessor::RuntimeFeatureControlObject *rfccObj = new RuntimeFeatureControlProcessor::RuntimeFeatureControlObject;

                int result = rfcObj->getRFCEnableParam(feature, rfccObj);
                EXPECT_EQ(rfccObj->enable, true);
		EXPECT_EQ(result, SUCCESS);

                delete rfccObj;
            }
        }

        delete rfcObj;
    }
}


TEST(rfcMgrTest, getEffectiveImmediateParam) {
    JSON *pJson = ParseJsonStr(xconfResp);
    if (pJson) {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        JSON *features = rfcObj->GetRuntimeFeatureControlJSON(pJson);

        if (features) {
            int numFeatures = GetJsonArraySize(features);

            if (numFeatures) {
                JSON* feature = GetJsonArrayItem(features, 1);
                RuntimeFeatureControlProcessor::RuntimeFeatureControlObject *rfccObj = new RuntimeFeatureControlProcessor::RuntimeFeatureControlObject;

                int result = rfcObj->getEffectiveImmediateParam(feature, rfccObj);
                EXPECT_EQ(rfccObj->effectiveImmediate, false);
		EXPECT_EQ(result, SUCCESS);

                delete rfccObj;
            }
        }

        delete rfcObj;
    }
}

TEST(rfcMgrTest, rfcStashStoreParams) {
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", "6964630676518908063", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor(); 
    rfcObj->rfcStashStoreParams();
    EXPECT_EQ(rfcObj->stashAccountId, "6964630676518908063");
    delete rfcObj;
}

TEST(rfcMgrTest, rfcStashRetrieveParams) {
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", "6964630676518908063", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->rfcStashStoreParams();
    rfcObj->rfcStashRetrieveParams();
    EXPECT_EQ(rfcObj->_accountId, "6964630676518908063");
    delete rfcObj;
}

TEST(rfcMgrTest, clearDB) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->clearDB();
    delete rfcObj;
}

TEST(rfcMgrTest, clearDBEnd) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->clearDBEnd();
    delete rfcObj;
}


TEST(rfcMgrTest, InitDownloadData) {
    DownloadData DwnLoc;
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->InitDownloadData(&DwnLoc);
    EXPECT_EQ(DwnLoc.pvOut, nullptr);
    EXPECT_EQ(DwnLoc.datasize, 0);
    EXPECT_EQ(DwnLoc.memsize, 0);
    delete rfcObj;
}

TEST(rfcMgrTest, set_RFCProperty) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::string name = "rfc";
    std::string value = "https://mockxconf/featureControl/getSettings";
    std::string xconfURL = "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Control.XconfUrl";
    writeToTr181storeFile(xconfURL, "https://mockxconf/featureControl/getSettings", "/opt/secure/RFC/tr181store.ini", Quoted);
    WDMP_STATUS status = rfcObj->set_RFCProperty(name, xconfURL, value);
    EXPECT_EQ(status, WDMP_SUCCESS);
    delete rfcObj;
}

TEST_F(RuntimeFeaturePropertiesTest, set_RFCPropertyLogsSetFailure) {
#if !defined(RDKB_SUPPORT) && !defined(RDKC)
    struct CurlMockState {
        long httpCode = simulated_http_code;
        CURLcode curlResult = simulated_curl_result;
        std::string response = simulated_response_body;
        ~CurlMockState()
        {
            simulated_http_code = httpCode;
            simulated_curl_result = curlResult;
            simulated_response_body = response;
        }
    } restoreCurlState;

    const std::string key = "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Control.XconfUrl";
    simulated_http_code = 200;
    simulated_curl_result = CURLE_OK;
    simulated_response_body =
        "{\"parameters\":[{\"name\":\"" + key +
        "\",\"value\":\"https://mockxconf\",\"dataType\":3,"
        "\"parameterCount\":1,\"message\":\"Failure\"}],\"statusCode\":1}";

    std::ofstream readyFile("/tmp/.tr69hostif_http_server_ready");
    ASSERT_TRUE(readyFile.is_open());
    readyFile << "ready";
    readyFile.close();
    ASSERT_FALSE(readyFile.fail());

    RuntimeFeatureControlProcessor processor;
    EXPECT_EQ(WDMP_FAILURE, processor.set_RFCProperty(
        "rfc", key, "https://newmockxconf"));
#endif
}

TEST(rfcMgrTest, GetXconfSelect) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->_RFCKeyAndValueMap[XCONF_URL_KEY_STR] = "https://mockxconfserver";
    rfcObj->_RFCKeyAndValueMap[XCONF_SELECTOR_KEY_STR] = "automation"; 
    rfcObj->GetXconfSelect();
    
    EXPECT_EQ(rfcObj->rfc_state, Redo);
    EXPECT_EQ(rfcObj->rfcSelectorSlot, "19");
    delete rfcObj;
    
}

TEST(rfcMgrTest, getJRPCTokenData) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    char post_data[] = "{\"jsonrpc\":\"2.0\",\"id\":\"3\",\"method\":\"org.rdk.AuthService.getExperience\", \"params\":{}}";
    char token_str[] =  "id";
    int result = rfcObj->getJRPCTokenData(token_str, post_data , sizeof(token_str));

    EXPECT_EQ(result , 0);
    delete rfcObj;

}

TEST(rfcMgrTest, executeCommandAndGetOutput) {
    const char *pArgs;
    std::string result; 	
    int ret = executeCommandAndGetOutput(eWpeFrameworkSecurityUtility, pArgs, result);
    EXPECT_EQ(ret , 0);
}

TEST(rfcMgrTest, executeCommandAndGetOutput_eRdkSsaCli) {
    const char *pArgs = NULL;
    std::string result;
    int ret = executeCommandAndGetOutput(eRdkSsaCli, pArgs, result);
    EXPECT_EQ(ret , -1);
}

TEST(rfcMgrTest, getRebootRequirement) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool result = rfcObj->getRebootRequirement();
    EXPECT_EQ(result, false);
    delete rfcObj;    
}

TEST(rfcMgrTest, ProcessXconfUrl) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::string xconfURL = "https://mockxconfserver";
    int result = rfcObj->ProcessXconfUrl(xconfURL.c_str());
    EXPECT_EQ(result , 0);
    delete rfcObj;
}

TEST(rfcMgrTest, updateTR181FileOpenFailurePreservesParameters) {
    RuntimeFeatureControlProcessor processor;
    std::list<std::string> paramList = {
        "TR181: Device.DeviceInfo.TestParameter true",
        "TR181: Device.DeviceInfo.OtherParameter value"
    };
    const std::list<std::string> originalParams = paramList;

    processor.updateTR181File(".", paramList);

    EXPECT_EQ(originalParams, paramList);
}

TEST(rfcMgrTest, updateTR181File) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::list<std::string> paramList;
    std::string newKey = "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.SWDLSpLimit.Enable";
    std::string newValue = "true";
    std::string data = "TR181: " + newKey + " " + newValue;
    int result ;
    paramList.push_back(data);
    rfcObj->updateTR181File(TR181_FILE_LIST, paramList);
    EXPECT_EQ(paramList.size() , 0);
    delete rfcObj;
}

TEST(rfcMgrTest, processXconfResponseConfigDataPart) {
    JSON *pJson = ParseJsonStr(xconfResp);
    if(pJson)
    {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        JSON *features = rfcObj->GetRuntimeFeatureControlJSON(pJson);
	JSON *bkp_features = features;
        if(bkp_features)
	{
            rfcObj->processXconfResponseConfigDataPart(bkp_features);	    
	}
	delete rfcObj;
    }
}

TEST(rfcMgrTest, CheckDeviceIsOFFline) {
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    rfc::DeviceStatus status =  rfcmgrObj->CheckDeviceIsOnline();
    EXPECT_EQ(status, RFCMGR_DEVICE_OFFLINE);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, CheckDeviceIsOnline) {
    write_on_file(GATEWAYIP_FILE, "IPV4 8.8.4.4");
    write_on_file(DNS_RESOLV_FILE, "nameserver 2.4.6.8");
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    rfc::DeviceStatus status =  rfcmgrObj->CheckDeviceIsOnline();
    EXPECT_EQ(status, RFCMGR_DEVICE_ONLINE);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, RFCManagerPostProcess) {
    write_on_file(RFC_MGR_IPTBLE_INIT_SCRIPT, "executing the iptables init script");
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    int result =  rfcmgrObj->RFCManagerPostProcess();
    EXPECT_EQ(result, 0);
}

TEST(rfcMgrTest, RFCManagerPostProcessScriptSucceeds) {
    ASSERT_EQ(0, system("mkdir -p /lib/rdk"));
    std::remove(RFC_MGR_IPTBLE_INIT_SCRIPT);
    write_on_file(RFC_MGR_IPTBLE_INIT_SCRIPT, "exit 0");
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    EXPECT_EQ(SUCCESS, rfcmgrObj->RFCManagerPostProcess());
    delete rfcmgrObj;
    std::remove(RFC_MGR_IPTBLE_INIT_SCRIPT);
}

TEST(rfcMgrTest, RFCManagerPostProcessScriptExecutionFails) {
    ASSERT_EQ(0, system("mkdir -p /lib/rdk"));
    std::remove(RFC_MGR_IPTBLE_INIT_SCRIPT);
    // A script killed by a signal makes v_secure_system return -1.
    write_on_file(RFC_MGR_IPTBLE_INIT_SCRIPT, "kill -KILL $$");
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    EXPECT_EQ(FAILURE, rfcmgrObj->RFCManagerPostProcess());
    delete rfcmgrObj;
    std::remove(RFC_MGR_IPTBLE_INIT_SCRIPT);
}

TEST(rfcMgrTest, CheckIProuteConnectivity) {
    write_on_file(GATEWAYIP_FILE, "IPV4 8.8.4.4");
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    int result =  rfcmgrObj->CheckIProuteConnectivity(GATEWAYIP_FILE);
    EXPECT_EQ(result, true);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, removed_GatewayIPFile) {
    std::remove(GATEWAYIP_FILE);
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    int result =  rfcmgrObj->CheckIProuteConnectivity(GATEWAYIP_FILE);
    EXPECT_EQ(result, true);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, CheckIPV6routeConnectivity) {
    write_on_file(GATEWAYIP_FILE, "IPV6 fe80::1ff:fe23:4567:890a");
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    int result =  rfcmgrObj->CheckIProuteConnectivity(GATEWAYIP_FILE);
    EXPECT_EQ(result, true);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, CheckInvalidIP) {
    std::remove(GATEWAYIP_FILE);
    write_on_file(GATEWAYIP_FILE, "192.256.0.1");
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    int result =  rfcmgrObj->CheckIProuteConnectivity(GATEWAYIP_FILE);
    EXPECT_EQ(result, true);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, InvalidGatewayIP_File) {
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    int result =  rfcmgrObj->CheckIProuteConnectivity(NULL);
    EXPECT_EQ(result, false);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, IsIarmBusConnected) {
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    bool result =  rfcmgrObj->IsIarmBusConnected();
    EXPECT_EQ(result, true);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, InitializeIARM) {
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    bool result = true;
    rfcmgrObj->InitializeIARM();
    EXPECT_EQ(result, true);
    delete rfcmgrObj;
}

#if defined(USE_IARMBUS)
struct InitializeIarmCase {
    IARM_Result_t initResult;
    IARM_Result_t connectResult;
    unsigned int connectCalls;
    unsigned int isConnectedCalls;
};

class InitializeIarmTest : public ::testing::TestWithParam<InitializeIarmCase> {
protected:
    void SetUp() override
    {
        iarmTestState = IarmTestState{};
    }

    void TearDown() override
    {
        iarmTestState = IarmTestState{};
    }
};

TEST_P(InitializeIarmTest, InitializesDisconnectedBusAndRegistersHandler)
{
    rfc::RFCManager manager;
    const InitializeIarmCase& testCase = GetParam();
    // The constructor initializes IARM; configure the explicit call afterwards.
    iarmTestState = IarmTestState{};
    iarmTestState.registered = 0;
    iarmTestState.initResult = testCase.initResult;
    iarmTestState.connectResult = testCase.connectResult;

    manager.InitializeIARM();

    EXPECT_EQ(1u, iarmTestState.initCalls);
    EXPECT_EQ(testCase.connectCalls, iarmTestState.connectCalls);
    EXPECT_EQ(testCase.isConnectedCalls, iarmTestState.isConnectedCalls);
    EXPECT_EQ(1u, iarmTestState.registerCalls);
    EXPECT_NE(nullptr, iarmTestState.handler);
    EXPECT_EQ(testCase.isConnectedCalls == 2 ? 1 : 0, iarmTestState.registered);
}

INSTANTIATE_TEST_SUITE_P(
    InitializationResults, InitializeIarmTest,
    ::testing::Values(
        InitializeIarmCase{IARM_RESULT_SUCCESS, IARM_RESULT_SUCCESS, 1, 2},
        InitializeIarmCase{IARM_RESULT_INVALID_STATE, IARM_RESULT_SUCCESS, 1, 2},
        InitializeIarmCase{IARM_RESULT_SUCCESS, IARM_RESULT_INVALID_STATE, 1, 2},
        InitializeIarmCase{IARM_RESULT_IPCCORE_FAIL, IARM_RESULT_SUCCESS, 0, 1},
        InitializeIarmCase{IARM_RESULT_SUCCESS, IARM_RESULT_IPCCORE_FAIL, 1, 1}));

class TermEventHandlerTest : public ::testing::TestWithParam<IARM_Result_t> {
protected:
    void SetUp() override
    {
        iarmTestState = IarmTestState{};
        iarmTestState.cleanupResult = GetParam();
    }

    void TearDown() override
    {
        iarmTestState = IarmTestState{};
    }
};

TEST_P(TermEventHandlerTest, PerformsAllCleanupInOrder)
{
    EXPECT_EQ(0, rfc::term_event_handler());

    const std::vector<std::string> expectedCalls = {"unregister", "disconnect", "term"};
    EXPECT_EQ(expectedCalls, iarmTestState.cleanupCalls);
    EXPECT_EQ(IARM_BUS_RDKVRFC_MGR_NAME, iarmTestState.unregisterOwner);
    EXPECT_EQ(IARM_BUS_RDK_RFCMGR_DWNLD_CONFIGURATION, iarmTestState.unregisterEvent);
}

INSTANTIATE_TEST_SUITE_P(
    CleanupResults, TermEventHandlerTest,
    ::testing::Values(IARM_RESULT_SUCCESS, IARM_RESULT_IPCCORE_FAIL));
#endif

TEST(rfcMgrTest, isDnsResolve) {
    write_on_file(DNS_RESOLV_FILE, "nameserver 2.4.6.8");
    int result = isDnsResolve(DNS_RESOLV_FILE);
    EXPECT_EQ(result, true);
}

TEST(rfcMgrTest, removed_DnsResolveFile) {
    std::string cmd = std::string("rm -rf ") + DNS_RESOLV_FILE;
    int status = system(cmd.c_str());
    EXPECT_EQ(status, 0);
    int result = isDnsResolve(DNS_RESOLV_FILE);
    EXPECT_EQ(result, false);
}

TEST(rfcMgrTest, InvalidDNS_File) {
    int result = isDnsResolve(NULL);
    EXPECT_EQ(result, false);
}

TEST(rfcMgrTest, removed_IP_ROUTE_File) {
    std::remove(IP_ROUTE_FLAG);
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    bool result =  rfcmgrObj->CheckIProuteConnectivity(GATEWAYIP_FILE);
    EXPECT_EQ(result, true);
    delete rfcmgrObj;
}

/*
 * Test-binary override of sleep(): runs an optional hook instead of
 * sleeping, otherwise behaves like the real sleep().
 */
static void (*g_sleepHook)(unsigned int callCount) = nullptr;
static unsigned int g_sleepCallCount = 0;

extern "C" unsigned int sleep(unsigned int seconds)
{
    if (g_sleepHook != nullptr) {
        g_sleepHook(++g_sleepCallCount);
        return 0;
    }
    usleep(seconds * 1000000U);
    return 0;
}

static void createRouteFlagOnFourthSleep(unsigned int callCount)
{
    if (callCount == 4) {
        write_on_file(IP_ROUTE_FLAG, "route available");
    }
}

TEST(rfcMgrTest, CheckIProuteConnectivityRouteFlagPresent) {
    write_on_file(IP_ROUTE_FLAG, "route available");
    write_on_file(GATEWAYIP_FILE, "IPV4 8.8.4.4");
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    EXPECT_TRUE(rfcmgrObj->CheckIProuteConnectivity(GATEWAYIP_FILE));
    delete rfcmgrObj;
    std::remove(IP_ROUTE_FLAG);
}

TEST(rfcMgrTest, CheckIProuteConnectivityUnknownIpType) {
    write_on_file(IP_ROUTE_FLAG, "route available");
    write_on_file(GATEWAYIP_FILE, "IPV8 1.2.3.4");
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    EXPECT_TRUE(rfcmgrObj->CheckIProuteConnectivity(GATEWAYIP_FILE));
    delete rfcmgrObj;
    std::remove(IP_ROUTE_FLAG);
}

TEST(rfcMgrTest, CheckIProuteConnectivityRouteFlagAppearsOnLastRetry) {
    std::remove(IP_ROUTE_FLAG);
    write_on_file(GATEWAYIP_FILE, "IPV4 8.8.4.4");
    g_sleepCallCount = 0;
    g_sleepHook = createRouteFlagOnFourthSleep;
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    EXPECT_FALSE(rfcmgrObj->CheckIProuteConnectivity(GATEWAYIP_FILE));
    EXPECT_EQ(4u, g_sleepCallCount);
    delete rfcmgrObj;
    g_sleepHook = nullptr;
    std::remove(IP_ROUTE_FLAG);
}

TEST(rfcMgrTest, CheckDeviceIsOnlineRouteConfigNotFound) {
    std::remove(IP_ROUTE_FLAG);
    write_on_file(GATEWAYIP_FILE, "IPV4 8.8.4.4");
    write_on_file(DNS_RESOLV_FILE, "nameserver 2.4.6.8");
    g_sleepCallCount = 0;
    g_sleepHook = createRouteFlagOnFourthSleep;
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    EXPECT_EQ(RFCMGR_DEVICE_OFFLINE, rfcmgrObj->CheckDeviceIsOnline());
    delete rfcmgrObj;
    g_sleepHook = nullptr;
    std::remove(IP_ROUTE_FLAG);
}

TEST(rfcMgrTest, checkIPConnectivity) {
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    bool result =  rfcmgrObj->CheckIPConnectivity();
    EXPECT_EQ(result, false);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, checkIPConnectivityWithErouterIP) {
    const std::string fakeBinDir = "/tmp/rfc_gtest_fake_dmcli";
    const std::string fakeDmcli = fakeBinDir + "/dmcli";
    const char* origPath = getenv("PATH");
    std::string originalPath = origPath ? origPath : "";

    ASSERT_EQ(0, system(("mkdir -p " + fakeBinDir).c_str()));
    write_on_file(fakeDmcli, "#!/bin/sh\necho 192.168.100.10\n");
    ASSERT_EQ(0, chmod(fakeDmcli.c_str(), 0755));
    setenv("PATH", (fakeBinDir + ":" + originalPath).c_str(), 1);

    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    EXPECT_EQ("192.168.100.10", rfcmgrObj->getErouterIPAddress());
    EXPECT_TRUE(rfcmgrObj->CheckIPConnectivity());
    delete rfcmgrObj;

    setenv("PATH", originalPath.c_str(), 1);
    system(("rm -rf " + fakeBinDir).c_str());
}

TEST(rfcMgrTest, manageCronJob) {
    std::string myCron = "0 5 * * * /tmp/script.sh";
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    rfcmgrObj->manageCronJob(myCron);
    EXPECT_EQ(0, 0);
    delete rfcmgrObj;
}

TEST(rfcMgrTest,Invalidcronformat) {
    std::string myCron = "0 5";
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    rfcmgrObj->manageCronJob(myCron);
    EXPECT_EQ(0, 0);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, RFCManagerProcess) {
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    int result =  rfcmgrObj->RFCManagerProcess();
    EXPECT_EQ(result, -1);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, RFCManagerProcessXconfRequest) {
    rfc::RFCManager *rfcmgrObj = new rfc::RFCManager();
    int result =  rfcmgrObj->RFCManagerProcessXconfRequest();
    EXPECT_EQ(result, FAILURE);
    delete rfcmgrObj;
}

TEST(rfcMgrTest, initializeXconf) {
    write_on_file("/tmp/partnerId3.dat", "default-parter");
    write_on_file("/tmp/estbmacfile", "01:23:45:67:89:ab");
    write_on_file("/tmp/version.txt", "imagename:TestImage");
    write_on_file("/tmp/device.properties", "MODEL_NUM=SKXI11ADS");
    write_on_file("/tmp/device.properties", "BUILD_TYPE=dev");
    write_on_file("/tmp/.manufacturer", "TestMFRname");
    xconf::XconfHandler *xconfObj = new xconf::XconfHandler();
    int resutl = xconfObj->initializeXconfHandler();
    EXPECT_EQ(xconfObj->_estb_mac_address, "01:23:45:67:89:ab");
    EXPECT_EQ(xconfObj->_partner_id, "default-parter");
    EXPECT_EQ(xconfObj->_firmware_version, "TestImage");
    EXPECT_EQ(xconfObj->_model_number, "SKXI11ADS");
    EXPECT_EQ(xconfObj->_build_type_str, "dev");
    EXPECT_EQ(xconfObj->_manufacturer, "TestMFRname");
    delete xconfObj;
}

TEST(rfcMgrTest, getAccountID_Unknown) {
    std::remove("/opt/secure/RFC/tr181store.ini");
    std::remove("/tmp/device.properties");
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->GetAccountID();
    EXPECT_EQ(0, 0);
    delete rfcObj;
}

TEST(rfcMgrTest, MAX_RETRIES) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    std::string boot_strap_xconf_url = "";
    int ret = rfcObj->GetBootstrapXconfUrl(boot_strap_xconf_url);
    std::cout << "boot_strap_xconf_url = " << boot_strap_xconf_url << std::endl;
    EXPECT_EQ(ret, 0);
    delete rfcObj;
}

TEST(rfcMgrTest, isXconfSelectorSlotProd_Disabled) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool ret = rfcObj->isXconfSelectorSlotProd();

    EXPECT_EQ(ret, false);
    delete rfcObj;
}

TEST(rfcMgrTest, get0verrideHashAndTime) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->rfc_state = Init;
    std::string hashValue;
    std::string valueTime;
    rfcObj->GetStoredHashAndTime(hashValue, valueTime);
    std::cout << "hashValue = " << hashValue << " valueTime = " << valueTime << std::endl;
    EXPECT_EQ(hashValue, "OVERRIDE_HASH");
    EXPECT_EQ(valueTime, "0");
    delete rfcObj;
}


TEST(rfcMgrTest, WHOAMI_SUPPORT_Disabled) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool result = rfcObj->checkWhoamiSupport();
    delete rfcObj;
    EXPECT_EQ(result, false);
}

TEST(rfcMgrTest, isMaintenanceDisabled) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool result = rfcObj->isMaintenanceEnabled();
    delete rfcObj;
    EXPECT_EQ(result, true);
}

TEST(rfcMgrTest, GetOsClass_Disabled) {
    writeToTr181storeFile("WHOAMI_SUPPORT", "true", "/tmp/device.properties", Plain);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->GetOsClass();
    EXPECT_EQ(0, 0);
    delete rfcObj;
}

TEST(rfcMgrTest, InvalidAccountId) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->stashAccountId = "Unknown";
    rfcObj->rfcStashStoreParams();
    EXPECT_EQ(0, 0);
    delete rfcObj;
}

TEST(rfcMgrTest, PERSISTENCEFILE) {
    writeToTr181storeFile("RFC_CONFIG_SERVER_URL", "", "/opt/rfc.properties", Quoted);
    /* Create Object for Xconf Handler */
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();

    int reqStatus = FAILURE;

    /* Initialize xconf Hanlder */
    int result = rfcObj->InitializeRuntimeFeatureControlProcessor();
    if(result == FAILURE)
    {
        RDK_LOG(RDK_LOG_ERROR, LOG_RFCMGR,"[%s][%d] Xconf Initialization ...!!\n", __FUNCTION__,__LINE__);
    }
    delete rfcObj;
    EXPECT_NE(result, FAILURE);
}

TEST(rfcMgrTest, LastFirmware) {
    writeToTr181storeFile("RFC_CONFIG_SERVER_URL", "https://mockxconf/featureControl/getSettings", "/opt/rfc.properties", Quoted);
    std::remove(RFC_LAST_VERSION);

    std::ofstream outfile(RFC_LAST_VERSION);
    outfile.close();

    /* Create Object for Xconf Handler */
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();

    int reqStatus = FAILURE;

    /* Initialize xconf Hanlder */
    int result = rfcObj->InitializeRuntimeFeatureControlProcessor();
    if(result == FAILURE)
    {
        RDK_LOG(RDK_LOG_ERROR, LOG_RFCMGR,"[%s][%d] Xconf Initialization ...!!\n", __FUNCTION__,__LINE__);
    }
    delete rfcObj;
    EXPECT_EQ(result, 0);
}

TEST(rfcMgrTest, LastFirmware_FileRemoved) {
    std::remove(RFC_LAST_VERSION);

    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    bool result = rfcObj->GetLastProcessedFirmware(RFC_LAST_VERSION);
    delete rfcObj;
    EXPECT_EQ(result, true);
}

TEST(rfcMgrTest, GetServURLFileNotFound) {
    std::remove(RFC_PROPERTIES_FILE);

    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    int result = rfcObj->GetServURL("/opt/rfc_.properties");
    delete rfcObj;
    EXPECT_EQ(result, FAILURE);
}

TEST(rfcMgrTest, updateHashInDB) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->bkup_hash = "testconfigsethash";
    rfcObj->updateHashInDB("TestConfigSetHash");
    delete rfcObj;
    EXPECT_EQ(0, 0);
}


TEST(rfcMgrTest, updateHashAndTimeInDB) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->updateHashAndTimeInDB("HTTP/1.1 200 OK\nContent-Type: application/json\nContent-Length: 123\n configSetHash:TestConfig configsethash:testconfig");
    delete rfcObj;
    EXPECT_EQ(0, 0);
}

TEST(rfcMgrTest, lowerconfigSetHash) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->updateHashAndTimeInDB("HTTP/1.1 200 OK\nContent-Type: application/json\nContent-Length: 123\n configsethash:testconfig");
    delete rfcObj;
    EXPECT_EQ(0, 0);
}

TEST(rfcMgrTest, noconfigSetHash) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->updateHashAndTimeInDB("HTTP/1.1 200 OK\nContent-Type: application/json\nContent-Length: 123\n ");
    delete rfcObj;
    EXPECT_EQ(0, 0);
}

TEST(rfcMgrTest, preProcessJsonResponse_rfcstate) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->rfc_state = Redo;
    rfcObj->_is_first_request = false;
    rfcObj->PreProcessJsonResponse(xconfResp);
    EXPECT_EQ(0, 0);
    delete rfcObj;
}

TEST(rfcMgrTest, Removed_PERSISTENCE_FILE) {
    std::remove(RFC_PROPERTIES_PERSISTENCE_FILE);
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    int reqStatus = FAILURE;
    int result = rfcObj->InitializeRuntimeFeatureControlProcessor();
    if(result == FAILURE)
    {
        RDK_LOG(RDK_LOG_ERROR, LOG_RFCMGR,"[%s][%d] Xconf Initialization ...!!\n", __FUNCTION__,__LINE__);
        delete rfcObj;
    } else {
	rfcObj->_boot_strap_xconf_url = "https://mockxconf";
        result = rfcObj->ProcessRuntimeFeatureControlReq();
        delete rfcObj;
    }
    EXPECT_EQ(0, 0);
}

TEST(rfcMgrTest, NotifyTelemetry2ErrorCode) {
    std::remove(RFC_LAST_VERSION);

    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->NotifyTelemetry2ErrorCode(80);
    delete rfcObj;
    EXPECT_EQ(0, 0);
}

TEST(rfcMgrTest, unknownAccountId) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->_RFCKeyAndValueMap.clear();
    rfcObj->GetValidAccountId();
    delete rfcObj;
    EXPECT_EQ(0, 0);
}

TEST(rfcMgrTest, GetValidAccountId) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->_RFCKeyAndValueMap[RFC_ACCOUNT_ID_KEY_STR] = "4123705941507160513";
    rfcObj->GetValidAccountId();
    delete rfcObj;
    EXPECT_EQ(0, 0);
}

TEST(rfcMgrTest, AccountId_SpecialChars) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->_RFCKeyAndValueMap[RFC_ACCOUNT_ID_KEY_STR] = "41237059415071605-13_";
    rfcObj->GetValidAccountId();
    delete rfcObj;
    EXPECT_EQ(0, 0);
}

TEST(rfcMgrTest, ValidPartnerId) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->rfc_state = Init;
    rfcObj->_is_first_request = true;
    rfcObj->PreProcessJsonResponse(xconfResp);
     rfcObj->_RFCKeyAndValueMap[RFC_PARTNER_ID_KEY_STR] = "comcast";
    rfcObj->GetValidPartnerId();
    EXPECT_EQ(rfcObj->_partner_id, "comcast");
    delete rfcObj;
}

TEST(rfcMgrTest, GetXconfSelect_ci) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->_RFCKeyAndValueMap[XCONF_URL_KEY_STR] = "https://mockxconfserver";
    rfcObj->_RFCKeyAndValueMap[XCONF_SELECTOR_KEY_STR] = "ci";
    rfcObj->GetXconfSelect();

    EXPECT_EQ(rfcObj->rfc_state, Redo);
    EXPECT_EQ(rfcObj->rfcSelectorSlot, "16");
    delete rfcObj;

}

TEST(rfcMgrTest, GetXconfSelect_Finish) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->_RFCKeyAndValueMap[XCONF_URL_KEY_STR] = "https://mockxconfserver";
    rfcObj->_RFCKeyAndValueMap[XCONF_SELECTOR_KEY_STR] = "finish";
    rfcObj->GetXconfSelect();

    EXPECT_EQ(rfcObj->rfc_state, Finish);
    EXPECT_EQ(rfcObj->rfcSelectorSlot, "8");
    delete rfcObj;

}

TEST(rfcMgrTest, processJsonResponseParseError) {

    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->ProcessJsonResponse(emptyXconfResp);
    delete rfcObj;
    EXPECT_EQ(0, 0);
}

TEST(rfcMgrTest, getJRPCTokenData_Nulltoken) {
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    char *post_data = NULL;
    char *token_str =  NULL;
    int result = rfcObj->getJRPCTokenData(token_str, post_data , sizeof(token_str));

    EXPECT_EQ(result , -1);
    delete rfcObj;
}


TEST(rfcMgrTest, notifyTelemetry2RemoteFeatures_RemovedFile) {
    std::remove("/opt/secure/RFC/rfcFeature.list"); 	
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->NotifyTelemetry2RemoteFeatures("/opt/secure/RFC/rfcFeature.list", "ACTIVE");
    EXPECT_EQ(0, 0);
    delete rfcObj;
}

TEST(rfcMgrTest, notifyTelemetry2RemoteFeatures_EmptyFile) {
    write_on_file("/opt/secure/RFC/rfcFeature.list", "");    	
    RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
    rfcObj->NotifyTelemetry2RemoteFeatures("/opt/secure/RFC/rfcFeature.list", "ACTIVE");
    EXPECT_EQ(0, 0);
    delete rfcObj;
}

TEST(rfcMgrTest, ConfigDataNotFound) {
    JSON *pJson = ParseJsonStr(configDataXconfResp);
    if(pJson)
    {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        JSON *features = rfcObj->GetRuntimeFeatureControlJSON(pJson);
        if(features)
        {
           rfcObj->CreateConfigDataValueMap(features);
        }
        EXPECT_EQ(rfcObj->_RFCKeyAndValueMap.size(), 0);
        delete rfcObj;
    }
}

TEST(rfcMgrTest, EmptyFeatures) {
    JSON *pJson = ParseJsonStr(emptyFeaturesXconfResp);
    if(pJson)
    {
        RuntimeFeatureControlProcessor *rfcObj = new RuntimeFeatureControlProcessor();
        JSON *features = rfcObj->GetRuntimeFeatureControlJSON(pJson);
        EXPECT_EQ(features, nullptr);
        delete rfcObj;
    }
}




// Integration tests with RFC system
TEST(rfcMgrTest, GetAccountID_LoadsValueFromStore)
{
    // Test loading valid AccountID
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "1234567890000000001", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor rfcObj;
    rfcObj.GetAccountID();
    EXPECT_EQ(rfcObj._accountId, "1234567890000000001");
    EXPECT_FALSE(StringCaseCompare(rfcObj._accountId, "Unknown"));
}

TEST(rfcMgrTest, GetAccountID_HandlesUnknownValue)
{
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "Unknown", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor rfcObj;
    rfcObj.GetAccountID();
    EXPECT_TRUE(StringCaseCompare(rfcObj._accountId, "Unknown"));
}

TEST(rfcMgrTest, GetAccountID_HandlesEmptyValue)
{
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor rfcObj;
    rfcObj.GetAccountID();
    EXPECT_TRUE(rfcObj._accountId.empty());
}

TEST(rfcMgrTest, GetValidAccountId_ReplacesUnknownWithAuthservice)
{
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "9876543210000000001", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor rfcObj;
    rfcObj.GetAccountID();
    rfcObj._RFCKeyAndValueMap[RFC_ACCOUNT_ID_KEY_STR] = "Unknown";
    rfcObj.GetValidAccountId();
    
    EXPECT_EQ(rfcObj._accountId, "9876543210000000001");
}

TEST(rfcMgrTest, GetValidAccountId_RejectsEmptyValue)
{
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "9876543210000000001", "/opt/secure/RFC/tr181store.ini", Quoted);
    RuntimeFeatureControlProcessor rfcObj;
    rfcObj.GetAccountID();
    rfcObj._RFCKeyAndValueMap[RFC_ACCOUNT_ID_KEY_STR] = "";
    rfcObj.GetValidAccountId();
    
    EXPECT_EQ(rfcObj._accountId, "9876543210000000001");
}

// L2 test equivalents - XCONF response processing
TEST(rfcMgrTest, XconfUnknownAccountID_ReplacedByAuthservice)
{
    // Simulates rfc_unknown_accountid L2 test
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "5555555550000000001", "/opt/secure/RFC/tr181store.ini", Quoted);
    
    RuntimeFeatureControlProcessor rfcObj;
    rfcObj.GetAccountID();
    
    std::string key = "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID";
    std::string xconfValue = "Unknown";
    std::string authserviceValue = "5555555550000000001";
    
    bool configChanged = rfcObj.isConfigValueChange("AccountId", key, xconfValue, authserviceValue);
    
    EXPECT_FALSE(configChanged);  // No update needed
    EXPECT_EQ(xconfValue, "5555555550000000001");  // Unknown replaced with authservice value
}

TEST(rfcMgrTest, XconfValidAccountID_UpdatesDatabase)
{
    // Simulates rfc_trigger_reboot L2 test
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "Unknown", "/opt/secure/RFC/tr181store.ini", Quoted);
    
    RuntimeFeatureControlProcessor rfcObj;
    rfcObj.GetAccountID();
    
    std::string key = "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID";
    std::string xconfValue = "1234567890000000001";
    std::string currentValue = "Unknown";
    
    bool configChanged = rfcObj.isConfigValueChange("AccountId", key, xconfValue, currentValue);
    
    EXPECT_TRUE(configChanged);  // Database update triggered
    EXPECT_EQ(xconfValue, "1234567890000000001");  // Valid value preserved
}

TEST(rfcMgrTest, XconfEmptyAccountID_IsRejected)
{
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "9876543210000000001", "/opt/secure/RFC/tr181store.ini", Quoted);
    
    RuntimeFeatureControlProcessor rfcObj;
    
    std::string key = "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID";
    std::string xconfValue = "";
    std::string currentValue = "9876543210000000001";
    
    bool configChanged = rfcObj.isConfigValueChange("AccountId", key, xconfValue, currentValue);
    
    EXPECT_FALSE(configChanged);  // Empty value rejected
}

// XCONF response processing tests
TEST(rfcMgrTest, ProcessXconfResponse_WithUnknownAccountID)
{
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "5555555550000000001", "/opt/secure/RFC/tr181store.ini", Quoted);
    
    RuntimeFeatureControlProcessor rfcObj;
    rfcObj.rfc_state = Init;
    rfcObj._is_first_request = true;
    
    rfcObj.PreProcessJsonResponse(xconfRespUnknownAccountId);
    int result = rfcObj.ProcessJsonResponse(xconfRespUnknownAccountId);
    
    EXPECT_GE(result, 0);
}

TEST(rfcMgrTest, ProcessXconfResponse_WithValidAccountID)
{
    writeToTr181storeFile("Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Feature.AccountInfo.AccountID", 
                          "Unknown", "/opt/secure/RFC/tr181store.ini", Quoted);
    
    RuntimeFeatureControlProcessor rfcObj;
    rfcObj.rfc_state = Init;
    rfcObj._is_first_request = true;
    
    rfcObj.PreProcessJsonResponse(xconfRespValidAccountId);
    int result = rfcObj.ProcessJsonResponse(xconfRespValidAccountId);
    
    EXPECT_GE(result, 0);
}


/* =====================================================================
 * RDK_isDbgSrvUnlocked() integration L1 tests
 *
 * RFC owns only this decision:
 *
 *   persistent file present && debug services unlocked
 *                      |
 *                      +--> use local RFC override
 *
 * All BUILD_TYPE / SIGNEDLAB / LABSIGNED_ENABLED / secure-debug-file
 * truth-table handling belongs to common_utilities.
 * ===================================================================== */

static const char *RUNTIME_FEATURE_LOCAL_URL =
    "https://local.mock/featureControl/getSettings";

static const char *RUNTIME_FEATURE_DEFAULT_URL =
    "https://default.mock/featureControl/getSettings";

static const char *RUNTIME_FEATURE_BOOTSTRAP_URL =
    "https://bootstrap.mock";

static const char *RUNTIME_FEATURE_BOOTSTRAP_FEATURE_URL =
    "https://bootstrap.mock/featureControl/getSettings";


static bool writeRuntimeFeatureL1File(
    const char *path,
    const char *contents)
{
    std::ofstream file(path, std::ios::out | std::ios::trunc);

    if (!file.is_open())
    {
        return false;
    }

    file << contents;
    file.close();

    return true;
}


static void prepareRuntimeFeatureL1Environment()
{
    /*
     * Prevent IsDirectBlocked() from affecting ProcessRuntimeFeatureControlReq().
     */
    std::remove(DIRECT_BLOCK_FILENAME);

    /*
     * XconfHandler test inputs.
     */
    writeRuntimeFeatureL1File(
        "/tmp/partnerId3.dat",
        "default-partner\n");

    writeRuntimeFeatureL1File(
        "/tmp/estbmacfile",
        "01:23:45:67:89:ab\n");

    writeRuntimeFeatureL1File(
        "/tmp/version.txt",
        "imagename:TestImage\n");

    writeRuntimeFeatureL1File(
        "/tmp/device.properties",
        "MODEL_NUM=SKXI11ADS\n"
        "BUILD_TYPE=dev\n");

    writeRuntimeFeatureL1File(
        "/tmp/.manufacturer",
        "TestMFRname\n");

    /*
     * Default RFC configuration.
     */
    writeToTr181storeFile(
        "RFC_CONFIG_SERVER_URL",
        RUNTIME_FEATURE_DEFAULT_URL,
        RFC_PROPERTIES_FILE,
        Plain);

    /*
     * Bootstrap RFC URL used when local override is unavailable/disabled.
     */
    writeToTr181storeFile(
        "Device.DeviceInfo.X_RDKCENTRAL-COM_RFC.Bootstrap.XconfUrl",
        RUNTIME_FEATURE_BOOTSTRAP_URL,
        BS_STORE_FILENAME,
        Quoted);
}


static void createRuntimeFeatureLocalOverride()
{
    writeToTr181storeFile(
        "RFC_CONFIG_SERVER_URL",
        RUNTIME_FEATURE_LOCAL_URL,
        RFC_PROPERTIES_PERSISTENCE_FILE,
        Plain);
}


static void removeRuntimeFeatureLocalOverride()
{
    std::remove(RFC_PROPERTIES_PERSISTENCE_FILE);
}


/*
 * ---------------------------------------------------------------------
 * InitializeRuntimeFeatureControlProcessor()
 * ---------------------------------------------------------------------
 *
 * Truth table:
 *
 * file present | feature enabled | expected
 * -------------------------------------------------------
 * yes          | true            | Local
 * yes          | false           | Init/default
 * no           | true            | Init/default
 * no           | false           | Init/default
 */


TEST(rfcMgrTest, DbgSrv_GetState_Unlocked)
{
    setDbgSrvUnlockedMock(true);
    unsigned int before = getDbgSrvUnlockedCallCountMock();

    EXPECT_TRUE(GetDbgSrvUnlockedState());
    EXPECT_EQ(getDbgSrvUnlockedCallCountMock(), before + 1);
}

TEST(rfcMgrTest, DbgSrv_GetState_Locked)
{
    setDbgSrvUnlockedMock(false);
    unsigned int before = getDbgSrvUnlockedCallCountMock();

    EXPECT_FALSE(GetDbgSrvUnlockedState());
    EXPECT_EQ(getDbgSrvUnlockedCallCountMock(), before + 1);
}

/*
 * Positive case:
 *
 * Local file exists AND debug services are unlocked.
 * RFC must select /opt/rfc.properties.
 */

TEST(rfcMgrTest, DbgSrv_Init_Unlocked_FilePresent)
{
    prepareRuntimeFeatureL1Environment();
    createRuntimeFeatureLocalOverride();

    isDbgSrvUnlocked = true;

    RuntimeFeatureControlProcessor rfcObj;

    int result =
        rfcObj.InitializeRuntimeFeatureControlProcessor();

    EXPECT_EQ(result, SUCCESS);
    EXPECT_EQ(
        rfcObj.rfc_state,
        Local);

    EXPECT_EQ(
        rfcObj._xconf_server_url,
        RUNTIME_FEATURE_LOCAL_URL);

    removeRuntimeFeatureLocalOverride();
}


/*
 * Security-negative case:
 *
 * Local override exists, but debug services are locked.
 * Presence of /opt/rfc.properties must NOT bypass the secure-debug gate.
 */
TEST(rfcMgrTest, DbgSrv_Init_Locked_FilePresent)
{
    prepareRuntimeFeatureL1Environment();
    createRuntimeFeatureLocalOverride();

    isDbgSrvUnlocked = false;

    RuntimeFeatureControlProcessor rfcObj;

    int result =
        rfcObj.InitializeRuntimeFeatureControlProcessor();

    EXPECT_EQ(result, SUCCESS);
    EXPECT_EQ(
        rfcObj.rfc_state,
        Init);

    EXPECT_NE(
        rfcObj._xconf_server_url,
        RUNTIME_FEATURE_LOCAL_URL);

    EXPECT_EQ(
        rfcObj._xconf_server_url,
        RUNTIME_FEATURE_DEFAULT_URL);

    removeRuntimeFeatureLocalOverride();
}


/*
 * Debug services unlocked but no persistent override exists.
 */
TEST(rfcMgrTest, DbgSrv_Init_Unlocked_FileAbsent)
{
    prepareRuntimeFeatureL1Environment();
    removeRuntimeFeatureLocalOverride();

    isDbgSrvUnlocked = true;

    RuntimeFeatureControlProcessor rfcObj;

    int result =
        rfcObj.InitializeRuntimeFeatureControlProcessor();

    EXPECT_EQ(result, SUCCESS);
    EXPECT_EQ(
        rfcObj.rfc_state,
        Init);

    EXPECT_EQ(
        rfcObj._xconf_server_url,
        RUNTIME_FEATURE_DEFAULT_URL);
}


/*
 * Neither condition permits local override.
 */
TEST(rfcMgrTest, DbgSrv_Init_Locked_FileAbsent)
{
    prepareRuntimeFeatureL1Environment();
    removeRuntimeFeatureLocalOverride();

    isDbgSrvUnlocked = false;

    RuntimeFeatureControlProcessor rfcObj;

    int result =
        rfcObj.InitializeRuntimeFeatureControlProcessor();

    EXPECT_EQ(result, SUCCESS);
    EXPECT_EQ(
        rfcObj.rfc_state,
        Init);

    EXPECT_EQ(
        rfcObj._xconf_server_url,
        RUNTIME_FEATURE_DEFAULT_URL);
}


/*
 * ---------------------------------------------------------------------
 * ProcessRuntimeFeatureControlReq()
 * ---------------------------------------------------------------------
 *
 * These validate the second secure-debug gate in the request path.
 *
 * HTTP 304 is intentionally used so DownloadRuntimeFeatutres() exits
 * through NO_RFC_UPDATE_REQUIRED without exercising unrelated JSON logic.
 */


/*
 * Local override remains selected when:
 *
 *     file present && debug services unlocked
 */
TEST(rfcMgrTest, DbgSrv_Process_Unlocked_FilePresent)
{
    prepareRuntimeFeatureL1Environment();
    createRuntimeFeatureLocalOverride();

    isDbgSrvUnlocked = true;

    simulated_http_code = 304;

    RuntimeFeatureControlProcessor rfcObj;

    rfcObj.rfc_state = Local;
    rfcObj._xconf_server_url =
        RUNTIME_FEATURE_LOCAL_URL;

    rfcObj._boot_strap_xconf_url =
        RUNTIME_FEATURE_BOOTSTRAP_URL;

    int result =
        rfcObj.ProcessRuntimeFeatureControlReq();

    EXPECT_EQ(result, SUCCESS);
    EXPECT_EQ(
        rfcObj._xconf_server_url,
        RUNTIME_FEATURE_LOCAL_URL);

    simulated_http_code = 200;

    removeRuntimeFeatureLocalOverride();
}


/*
 * Critical negative request-path case:
 *
 * Persistent override exists but Common Utilities reports the runtime
 * feature disabled. RFC must switch to Bootstrap.
 */
TEST(rfcMgrTest, DbgSrv_Process_Locked_FilePresent)
{
    prepareRuntimeFeatureL1Environment();
    createRuntimeFeatureLocalOverride();

    isDbgSrvUnlocked = false;

    simulated_http_code = 304;

    RuntimeFeatureControlProcessor rfcObj;

    rfcObj.rfc_state = Init;

    rfcObj._xconf_server_url =
        RUNTIME_FEATURE_LOCAL_URL;

    rfcObj._boot_strap_xconf_url =
        RUNTIME_FEATURE_BOOTSTRAP_URL;

    int result =
        rfcObj.ProcessRuntimeFeatureControlReq();

    EXPECT_EQ(result, SUCCESS);

    EXPECT_EQ(
        rfcObj._xconf_server_url,
        RUNTIME_FEATURE_BOOTSTRAP_FEATURE_URL);

    simulated_http_code = 200;

    removeRuntimeFeatureLocalOverride();
}


/*
 * Debug services unlocked alone is insufficient.
 * Persistent override must also exist.
 */
TEST(rfcMgrTest, DbgSrv_Process_Unlocked_FileAbsent)
{
    prepareRuntimeFeatureL1Environment();
    removeRuntimeFeatureLocalOverride();

    isDbgSrvUnlocked = true;

    simulated_http_code = 304;

    RuntimeFeatureControlProcessor rfcObj;

    rfcObj.rfc_state = Init;

    rfcObj._xconf_server_url =
        RUNTIME_FEATURE_DEFAULT_URL;

    rfcObj._boot_strap_xconf_url =
        RUNTIME_FEATURE_BOOTSTRAP_URL;

    int result =
        rfcObj.ProcessRuntimeFeatureControlReq();

    EXPECT_EQ(result, SUCCESS);
    EXPECT_EQ(
        rfcObj._xconf_server_url,
        RUNTIME_FEATURE_BOOTSTRAP_FEATURE_URL);

    simulated_http_code = 200;
}


/*
 * File absent and debug services locked.
 * Bootstrap path must be selected.
 */
TEST(rfcMgrTest, DbgSrv_Process_Locked_FileAbsent)
{
    prepareRuntimeFeatureL1Environment();
    removeRuntimeFeatureLocalOverride();

    isDbgSrvUnlocked = false;

    simulated_http_code = 304;

    RuntimeFeatureControlProcessor rfcObj;

    rfcObj.rfc_state = Init;

    rfcObj._xconf_server_url =
        RUNTIME_FEATURE_DEFAULT_URL;

    rfcObj._boot_strap_xconf_url =
        RUNTIME_FEATURE_BOOTSTRAP_URL;

    int result =
        rfcObj.ProcessRuntimeFeatureControlReq();

    EXPECT_EQ(result, SUCCESS);
    EXPECT_EQ(
        rfcObj._xconf_server_url,
        RUNTIME_FEATURE_BOOTSTRAP_FEATURE_URL);

    simulated_http_code = 200;
}


#if !defined(RDKB_SUPPORT) && !defined(RDKC)
static void skipConfigTestSleep(unsigned int)
{
}

class ProcessConfigDataTest : public RuntimeFeaturePropertiesTest {
protected:
    void SetUp() override
    {
        RuntimeFeaturePropertiesTest::SetUp();
        if (HasFatalFailure()) {
            return;
        }
        SaveFile("/tmp/rfcdefaults.ini");
        SaveFile(BS_STORE_FILENAME);
        SaveFile("/opt/secure/RFC/tr181.list");
        originalHttpCode_ = simulated_http_code;
        originalCurlResult_ = simulated_curl_result;
        originalResponse_ = simulated_response_body;
        originalSleepHook_ = g_sleepHook;
        originalSleepCount_ = g_sleepCallCount;
        configureSecureSystemMock(1, 0);
        simulated_http_code = 200;
        simulated_curl_result = CURLE_OK;
        simulated_response_body = "{\"statusCode\":0}";
        g_sleepHook = skipConfigTestSleep;
        WriteTestFile(BS_STORE_FILENAME, "");
        WriteTestFile("/opt/secure/RFC/tr181.list", "");
        WriteTestFile("/tmp/device.properties", "ENABLE_MAINTENANCE=false\n");
    }

    void TearDown() override
    {
        if (features_) {
            FreeJson(features_);
        }
        configureSecureSystemMock(0, 0);
        simulated_http_code = originalHttpCode_;
        simulated_curl_result = originalCurlResult_;
        simulated_response_body = originalResponse_;
        g_sleepHook = originalSleepHook_;
        g_sleepCallCount = originalSleepCount_;
        RuntimeFeaturePropertiesTest::TearDown();
    }

    static void WriteTestFile(const char* path, const std::string& content)
    {
        std::ofstream file(path, std::ios::trunc);
        ASSERT_TRUE(file.is_open()) << path;
        file << content;
        file.close();
        ASSERT_FALSE(file.fail()) << path;
    }

    void PrepareConfig(const std::string& key, const std::string& value,
                       const std::string& currentValue = "old")
    {
        ASSERT_NO_FATAL_FAILURE(
            WriteTestFile("/tmp/rfcdefaults.ini", key + "=\"" + currentValue + "\"\n"));
        std::string json = "[{\"name\":\"ConfigTest\",\"configData\":{\"tr181." +
                           key + "\":\"" + value + "\"}}]";
        features_ = ParseJsonStr(&json[0]);
        ASSERT_NE(nullptr, features_);
    }

    JSON* features_ = nullptr;
    long originalHttpCode_ = simulated_http_code;
    CURLcode originalCurlResult_ = simulated_curl_result;
    std::string originalResponse_ = simulated_response_body;
    void (*originalSleepHook_)(unsigned int) = g_sleepHook;
    unsigned int originalSleepCount_ = g_sleepCallCount;
};

TEST_F(ProcessConfigDataTest, UnchangedValueDoesNotRequestReboot)
{
    ASSERT_NO_FATAL_FAILURE(PrepareConfig("Device.DeviceInfo.TestParameter", "same", "same"));
    RuntimeFeatureControlProcessor processor;
    processor.isRebootRequired = false;

    processor.processXconfResponseConfigDataPart(features_);

    EXPECT_FALSE(processor.isRebootRequired);
    EXPECT_EQ("TR181: Device.DeviceInfo.TestParameter same",
              readFileContent("/opt/secure/RFC/tr181.list"));
}

TEST_F(ProcessConfigDataTest, EmptyValueIsRejected)
{
    ASSERT_NO_FATAL_FAILURE(PrepareConfig("Device.DeviceInfo.TestParameter", ""));
    RuntimeFeatureControlProcessor processor;
    processor.isRebootRequired = false;

    processor.processXconfResponseConfigDataPart(features_);

    EXPECT_TRUE(readFileContent("/opt/secure/RFC/tr181.list").empty());
    EXPECT_FALSE(processor.isRebootRequired);
}

TEST_F(ProcessConfigDataTest, FailedXconfUrlValidationSkipsUpdate)
{
    ASSERT_NO_FATAL_FAILURE(PrepareConfig(BOOTSTRAP_XCONF_URL_KEY_STR, "https://mockxconf"));
    simulated_http_code = 500;
    RuntimeFeatureControlProcessor processor;
    processor.isRebootRequired = false;

    processor.processXconfResponseConfigDataPart(features_);

    EXPECT_TRUE(processor._url_validation_in_progress);
    EXPECT_TRUE(readFileContent("/opt/secure/RFC/tr181.list").empty());
    EXPECT_FALSE(processor.isRebootRequired);
}

TEST_F(ProcessConfigDataTest, HttpsTelemetryUrlNotifiesTelemetry)
{
    ASSERT_NO_FATAL_FAILURE(PrepareConfig(TELEMETRY_CONFIG_URL, "https://mockxconf/telemetry"));
    RuntimeFeatureControlProcessor processor;
    processor.isRebootRequired = false;

    processor.processXconfResponseConfigDataPart(features_);

    EXPECT_EQ(1u, getTelemetryNotificationCount());
    EXPECT_EQ(std::string("TR181: ") + TELEMETRY_CONFIG_URL + " https://mockxconf/telemetry",
              readFileContent("/opt/secure/RFC/tr181.list"));
}

TEST_F(ProcessConfigDataTest, TelemetryNotificationFailureDoesNotDiscardUpdate)
{
    ASSERT_NO_FATAL_FAILURE(PrepareConfig(TELEMETRY_CONFIG_URL, "https://mockxconf/telemetry"));
    configureSecureSystemMock(1, -1);
    RuntimeFeatureControlProcessor processor;
    processor.isRebootRequired = false;

    processor.processXconfResponseConfigDataPart(features_);

    EXPECT_EQ(1u, getTelemetryNotificationCount());
    EXPECT_EQ(std::string("TR181: ") + TELEMETRY_CONFIG_URL + " https://mockxconf/telemetry",
              readFileContent("/opt/secure/RFC/tr181.list"));
}

TEST_F(ProcessConfigDataTest, NonHttpsTelemetryUrlDoesNotNotifyTelemetry)
{
    ASSERT_NO_FATAL_FAILURE(PrepareConfig(TELEMETRY_CONFIG_URL, "http://mockxconf/telemetry"));
    RuntimeFeatureControlProcessor processor;
    processor.isRebootRequired = false;

    processor.processXconfResponseConfigDataPart(features_);

    EXPECT_EQ(0u, getTelemetryNotificationCount());
    EXPECT_EQ(std::string("TR181: ") + TELEMETRY_CONFIG_URL + " http://mockxconf/telemetry",
              readFileContent("/opt/secure/RFC/tr181.list"));
}

TEST_F(ProcessConfigDataTest, AccountUpdateNotifiesTelemetryAndRequestsMaintenanceReboot)
{
    ASSERT_NO_FATAL_FAILURE(PrepareConfig(RFC_ACCOUNT_ID_KEY_STR, "123456789"));
    ASSERT_NO_FATAL_FAILURE(
        WriteTestFile("/tmp/device.properties", "ENABLE_MAINTENANCE=true\n"));
    RuntimeFeatureControlProcessor processor;
    processor.isRebootRequired = false;

    processor.processXconfResponseConfigDataPart(features_);

    EXPECT_EQ(1u, getAccountNotificationCount());
    EXPECT_TRUE(processor.isRebootRequired);
    EXPECT_EQ(std::string("TR181: ") + RFC_ACCOUNT_ID_KEY_STR + " 123456789",
              readFileContent("/opt/secure/RFC/tr181.list"));
}
#endif

class DownloadRuntimeFeaturesTest : public RuntimeFeaturePropertiesTest {
protected:
    void SetUp() override
    {
        ASSERT_NO_FATAL_FAILURE(RuntimeFeaturePropertiesTest::SetUp());
        SaveFile(VARIABLEFILE);
        SaveFile(markerPath_);
        DIR* directory = opendir("/opt/secure/RFC");
        ASSERT_NE(nullptr, directory);
        while (struct dirent* entry = readdir(directory)) {
            if (strncmp(entry->d_name, ".RFC_", 5) == 0) {
                const std::string path = std::string("/opt/secure/RFC/") + entry->d_name;
                SaveFile(path.c_str());
            }
        }
        closedir(directory);

        configureSecureSystemMock(1, 0);
        simulated_curl_result = CURLE_OK;
        simulated_http_code = 404;
        simulated_response_body.clear();
#ifdef LIBRDKCERTSELECTOR
        rdkcertselector_mock_reset();
        rdkcertselector_mock_set_get_cert(certselectorOk, certificateUri_, certificatePassword_);
#endif
        ASSERT_EQ(0, allocDowndLoadDataMem(&body_, DEFAULT_DL_ALLOC));
        ASSERT_EQ(0, allocDowndLoadDataMem(&headers_, DEFAULT_DL_ALLOC));
    }

    void TearDown() override
    {
        free(body_.pvOut);
        free(headers_.pvOut);
        simulated_http_code = originalHttpCode_;
        simulated_curl_result = originalCurlResult_;
        simulated_response_body = originalResponse_;
        configureSecureSystemMock(0, 0);
#ifdef LIBRDKCERTSELECTOR
        rdkcertselector_mock_reset();
#endif
        RuntimeFeaturePropertiesTest::TearDown();
    }

    const char* markerPath_ = "/opt/secure/RFC/.RFC_HTTP404_TEST";
    DownloadData body_{};
    DownloadData headers_{};
    long originalHttpCode_ = simulated_http_code;
    CURLcode originalCurlResult_ = simulated_curl_result;
    std::string originalResponse_ = simulated_response_body;
#ifdef LIBRDKCERTSELECTOR
    char certificateUri_[32] = "file:///tmp/client.p12";
    char certificatePassword_[16] = "test-password";
#endif
};

TEST_F(DownloadRuntimeFeaturesTest, Http404ClearsStaleFeatureFiles)
{
    for (const char* path : {markerPath_, VARIABLEFILE}) {
        std::ofstream file(path);
        ASSERT_TRUE(file.is_open()) << path;
        file << "stale feature";
        file.close();
        ASSERT_FALSE(file.fail()) << path;
    }

    RuntimeFeatureControlProcessor processor;
    processor._url_validation_in_progress = false;

    EXPECT_EQ(FAILURE, processor.DownloadRuntimeFeatutres(
        &body_, &headers_, "https://mockxconf/featureControl/getSettings"));
    EXPECT_FALSE(fileExists(markerPath_));
    EXPECT_FALSE(fileExists(VARIABLEFILE));
}

GTEST_API_ int main(int argc, char *argv[]){
    ::testing::InitGoogleTest(&argc, argv);

    cout << "Starting GTEST===========================>" << endl;
    return RUN_ALL_TESTS();
}
