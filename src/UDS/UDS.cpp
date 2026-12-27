#include "UDS.h"
#include "CAN/CAN.h"

static constexpr uint16_t DID_SYSTEM_NAME = 0xF197;
static constexpr uint8_t SID_TESTER_PRESENT = 0x3E;

static UDSServer_t srv;
static UDSTpISOTpC_t tp;

static ACAN2515 *can_ptr = nullptr;
static BootloaderSettings *settings_ptr = nullptr;

bool bootloader_mode = false;
bool uds_tx_enabled = true;
bool uds_programming_preconditions_met = true;

static uint8_t session_type = UDS_LEV_DS_DS;

__attribute__((weak))
UDSErr_t uds_user_event(UDSServer_t *srv, UDSEvent_t ev, void *arg) {
    (void)srv; (void)ev; (void)arg;
    return UDS_NRC_ServiceNotSupported;
}

static UDSErr_t comm_ctrl(const UDSServer_t *srv, const UDSCommCtrlArgs_t *a) {
    if (srv->sessionType == UDS_LEV_DS_DS) {
        return UDS_NRC_ServiceNotSupportedInActiveSession;
    }

    if (!(a->commType & UDS_CTP_NCM)) {
        return UDS_NRC_RequestOutOfRange;
    }

    switch (a->ctrlType) {
        case UDS_LEV_CTRLTP_ERXTX: {
            uds_tx_enabled = true;
            return UDS_OK;
        }

        case UDS_LEV_CTRLTP_ERXDTX:
        case UDS_LEV_CTRLTP_DRXTX: {
            uds_tx_enabled = false;
            return UDS_OK;
        }

        default: {
            return UDS_NRC_SubFunctionNotSupported;
        }
    }
}

static UDSErr_t session_ctrl(const UDSServer_t *srv, UDSDiagSessCtrlArgs_t *a) {
    if (a->type == UDS_LEV_DS_PRGS) {
        // Two deliberate steps: only from extendedDiagnosticSession
        if (srv->sessionType != UDS_LEV_DS_EXTDS && srv->sessionType != UDS_LEV_DS_PRGS) {
            return UDS_NRC_SubFunctionNotSupportedInActiveSession;
        }
        if (!bootloader_mode && !uds_programming_preconditions_met) {
            return UDS_NRC_ConditionsNotCorrect;
        }
    }

    if (a->type == UDS_LEV_DS_DS) {
        uds_tx_enabled = true;
    }

    a->p2_ms = UDS_P2_MS;
    a->p2_star_ms = UDS_P2_STAR_MS;
    return UDS_OK;
}

// The application only answers discovery (TesterPresent, handled by the library),
// its name and the switch to the bootloader. The rest is for the bootloader.
static bool allowed_in_application(UDSEvent_t ev) {
    switch (ev) {
        case UDS_EVT_Err:
        case UDS_EVT_SessionTimeout:
        case UDS_EVT_DiagSessCtrl:
        case UDS_EVT_ReadDataByIdent: {
            return true;
        }

        default: {
            return false;
        }
    }
}

static UDSErr_t fn(UDSServer_t *srv, UDSEvent_t ev, void *arg) {
    if (!bootloader_mode && !allowed_in_application(ev)) {
        return UDS_NRC_ServiceNotSupported;
    }

    switch (ev) {
        case UDS_EVT_Err: {
            UDSErr_t *p_err = (UDSErr_t *)arg;
            Serial.print("Err: ");
            Serial.println(*p_err);
            break;
        }

        case UDS_EVT_SessionTimeout: {
            uds_tx_enabled = true;
            return uds_user_event(srv, ev, arg);
        }

        case UDS_EVT_DiagSessCtrl: {
            return session_ctrl(srv, (UDSDiagSessCtrlArgs_t *)arg);
        }

        case UDS_EVT_CommCtrl: {
            return comm_ctrl(srv, (UDSCommCtrlArgs_t *)arg);
        }

        case UDS_EVT_EcuReset: {
            return UDS_OK;
        }

        case UDS_EVT_DoScheduledReset: {
            Serial.flush();
            rp2040.reboot();
            return UDS_OK;
        }

        case UDS_EVT_ReadDataByIdent: {
            UDSRDBIArgs_t *r = (UDSRDBIArgs_t *)arg;
            switch (r->dataId) {
                case DID_SYSTEM_NAME: {
                    std::string name = settings_ptr->getName();
                    return (UDSErr_t)r->copy(srv, name.data(), name.size());
                }

                default: {
                    return UDS_NRC_RequestOutOfRange;
                }
            }
        }

        default: {
            UDSErr_t err = uds_user_event(srv, ev, arg);
            if (err == UDS_NRC_ServiceNotSupported) {
                Serial.printf("Unhandled event %s (%d)\n", UDSEventToStr(ev), ev);
            }
            return err;
        }
    }
    return UDS_NRC_ServiceNotSupported;
}

void uds_server_init(ACAN2515 &_can, BootloaderSettings &_settings) {
    can_ptr = &_can;
    settings_ptr = &_settings;

    const uint32_t req_id  = UDS_BASE_ID + settings_ptr->getId();
    const uint32_t resp_id = req_id ^ UDS_MAX_DEVICES;

    UDSErr_t err = UDSServerInit(&srv);
    if (UDS_OK != err) {
        Serial.print("UDSServerInit failed with err: ");
        Serial.println(UDSErrToStr(err));
        while (1);
    }

    err = UDSServerTpISOTpCInit(&tp, req_id, resp_id, UDS_FUNC_ID);
    if (UDS_OK != err) {
        Serial.print("UDSServerTpISOTpCInit failed with err: ");
        Serial.println(UDSErrToStr(err));
        while (1);
    }

    srv.tp = &tp.hdl;
    srv.fn = fn;

    CAN.begin(CAN_PRINT_BASE_ID + settings_ptr->getId());

    // The application handed over: the tester is already in programmingSession
    if (bootloader_mode && settings_ptr->isRecovery()) {
        srv.sessionType = UDS_LEV_DS_PRGS;
    }
}

void uds_server_poll() {
    UDSServerPoll(&srv);

    // Wait until the answer to the session change is sent
    if (srv.requestInProgress) {
        return;
    }
    session_type = srv.sessionType;

    // Programming happens in the bootloader, see uds_server_init()
    if (session_type == UDS_LEV_DS_PRGS && !bootloader_mode) {
        settings_ptr->setRecovery(true);
        Serial.flush();
        rp2040.reboot();
    }
}

uint8_t uds_session_type() {
    return session_type;
}

extern "C" __attribute__((used))
uint32_t isotp_user_get_us(void) { return micros(); }

extern "C" __attribute__((used))
void isotp_user_debug(const char *fmt, ...) { (void)fmt; }

bool can_send(uint32_t id, const uint8_t *data, uint8_t size, uint32_t timeout_ms) {
    if (size > 8) {
        return false;
    }

    CANMessage frame;
    frame.id  = id;
    frame.ext = (id > 0x7FF);
    frame.len = size;
    memcpy(frame.data, data, size);

    const uint32_t start = millis();
    while(!can_ptr->tryToSend(frame)) {
        if (millis() - start >= timeout_ms) {
            return false;
        }
    }
    return true;
}

extern "C" __attribute__((used))
int isotp_user_send_can(uint32_t arb_id, const uint8_t *data, const uint8_t size, void *ud) {
    return can_send(arb_id, data, size, CAN_TX_TIMEOUT_MS) ? ISOTP_RET_OK : ISOTP_RET_ERROR;
}

// Sent to this node or to everyone
bool is_uds_frame(const CANMessage &msg) {
    return msg.id == tp.phys_sa || msg.id == tp.func_sa;
}

// A tester is here: TesterPresent sent to everyone, or anything sent to this node
bool uds_is_tester_frame(const CANMessage &msg) {
    if (msg.id == tp.phys_sa) {
        return true;
    }

    const bool single_frame = msg.len >= 2 && (msg.data[0] >> 4) == 0;
    return msg.id == tp.func_sa && single_frame && msg.data[1] == SID_TESTER_PRESENT;
}

void isotp_recv(const CANMessage &msg) {
    const uint32_t id   = msg.id;
    const uint8_t  len  = msg.len;
    const uint8_t *data = msg.data;

    if (8 < len || msg.rtr) {
        return;
    }

    if (id == tp.phys_sa) {
        isotp_on_can_message(&tp.phys_link, data, len);

    } else if (id == tp.func_sa) {
        if (tp.phys_link.receive_status != ISOTP_RECEIVE_STATUS_IDLE) {
            return;
        }
        isotp_on_can_message(&tp.func_link, data, len);
    }
}
