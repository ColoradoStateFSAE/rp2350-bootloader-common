#include "UDS.h"

static constexpr uint16_t DID_SYSTEM_NAME = 0xF197;

static UDSServer_t srv;
static UDSTpISOTpC_t tp;

static ACAN2515 *can_ptr = nullptr;
static BootloaderSettings *settings_ptr = nullptr;

bool uds_tx_enabled = true;

__attribute__((weak))
UDSErr_t uds_user_event(UDSServer_t *srv, UDSEvent_t ev, void *arg) {
    (void)srv; (void)ev; (void)arg;
    return UDS_NRC_ServiceNotSupported;
}

static UDSErr_t comm_ctrl(const UDSServer_t *srv, const UDSCommCtrlArgs_t *a) {
    // The default session has no timeout that would turn TX back on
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

static UDSErr_t fn(UDSServer_t *srv, UDSEvent_t ev, void *arg) {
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
            if (((UDSDiagSessCtrlArgs_t *)arg)->type == UDS_LEV_DS_DS) {
                uds_tx_enabled = true;
            }
            return UDS_OK;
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

    const uint32_t req_id  = BootloaderSettings::UDS_BASE_ID + settings_ptr->getId();
    const uint32_t resp_id = req_id ^ BootloaderSettings::UDS_MAX_DEVICES;

    UDSErr_t err = UDSServerInit(&srv);
    if (UDS_OK != err) {
        Serial.print("UDSServerInit failed with err: ");
        Serial.println(UDSErrToStr(err));
        while (1);
    }

    err = UDSServerTpISOTpCInit(&tp, req_id, resp_id, BootloaderSettings::UDS_FUNC_ID);
    if (UDS_OK != err) {
        Serial.print("UDSServerTpISOTpCInit failed with err: ");
        Serial.println(UDSErrToStr(err));
        while (1);
    }

    srv.tp = &tp.hdl;
    srv.fn = fn;
}

void uds_server_poll() {
    UDSServerPoll(&srv);
}

extern "C" __attribute__((used))
uint32_t isotp_user_get_us(void) { return micros(); }

extern "C" __attribute__((used))
void isotp_user_debug(const char *fmt, ...) { (void)fmt; }

extern "C" __attribute__((used))
int isotp_user_send_can(uint32_t arb_id, const uint8_t *data, const uint8_t size, void *ud) {
    if (size > 8) {
        return ISOTP_RET_ERROR;
    }

    CANMessage frame;
    frame.id  = arb_id;
    frame.ext = (arb_id > 0x7FF);
    frame.len = size;
    memcpy(frame.data, data, size);

    // Try to send for 10 ms
    const uint32_t start = millis();
    while(!can_ptr->tryToSend(frame)) {
        if (millis() - start > 10) {
            return ISOTP_RET_ERROR;
        }
    }
    return ISOTP_RET_OK;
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
