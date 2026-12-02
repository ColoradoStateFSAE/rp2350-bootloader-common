#include "UDS.h"

UDSServer_t srv;
UDSTpISOTpC_t tp;

static ACAN2515 *can_ptr = nullptr;
static BootloaderSettings *settings_ptr = nullptr;

static UDSErr_t fn(UDSServer_t *srv, UDSEvent_t ev, void *arg) {
    Serial.print("Got event ");
    Serial.print(ev);
    Serial.print(", (");
    Serial.print(UDSEventToStr(ev));
    Serial.println(")");

    switch (ev) {
        case UDS_EVT_Err: {
            UDSErr_t *p_err = (UDSErr_t *)arg;
            Serial.print("Err: ");
            Serial.println(*p_err);
            break;
        }

        case UDS_EVT_DiagSessCtrl: {
            return UDS_OK;
        }

        case UDS_EVT_EcuReset: {
            Serial.println("EcuReset");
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
                case 0xF197: {
                    std::string name = settings_ptr->getName();
                    return (UDSErr_t)r->copy(srv, name.data(), name.size());
                }

                default: {
                    return UDS_NRC_RequestOutOfRange;
                }
            }
        }

        default:
            Serial.printf("Unhandled event %s (%d)\n", UDSEventToStr(ev), ev);
            return UDS_NRC_ServiceNotSupported;
        }
    return UDS_NRC_ServiceNotSupported;
}

void uds_server_init(ACAN2515 &_can, BootloaderSettings &_settings) {
    can_ptr = &_can;
    settings_ptr = &_settings;

    UDSErr_t err = UDSServerInit(&srv);
    if (UDS_OK != err) {
        Serial.print("UDSServerInit failed with err: ");
        Serial.println(UDSErrToStr(err));
        while (1);
    }

    err = UDSServerTpISOTpCInit(&tp, 0x7E0, 0x7E8, 0x7DF);
    if (UDS_OK != err) {
        Serial.print("UDSServerTpISOTpCInit failed with err: ");
        Serial.println(UDSErrToStr(err));
        while (1);
    }

    srv.tp = &tp.hdl;
    srv.fn = fn;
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

    const uint32_t start = millis();
    while(!can_ptr->tryToSend(frame)) {
        if (millis() - start > 10) {
            return ISOTP_RET_ERROR;
        }
    }
    return ISOTP_RET_OK;
}

extern void isotp_recv(UDSTpISOTpC_t *tp, const CANMessage& msg) {
    const uint32_t id   = msg.id;
    const uint8_t  len  = msg.len;
    const uint8_t *data = msg.data;

    if (8 < len || msg.rtr) {
        return;
    }

    if (id == tp->phys_sa) {
        isotp_on_can_message(&tp->phys_link, data, len);

    } else if (id == tp->func_sa) {
        if (tp->phys_link.receive_status != ISOTP_RECEIVE_STATUS_IDLE) {
            return;
        }
        isotp_on_can_message(&tp->func_link, data, len);
    }
}
