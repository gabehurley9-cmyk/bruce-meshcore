
#include "MeshCoreClient.h"
#include "modules/ble/ble_common.h"
#include "core/display.h"
#include <Arduino.h>
#include <globals.h>

namespace {
    constexpr char SERVICE_UUID[] =
        "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";

    constexpr char RX_UUID[] =
        "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";

    constexpr char TX_UUID[] =
        "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

    MeshCoreClient* activeClient = nullptr;
    MeshCoreClient meshCoreClient;
}

bool MeshCoreClient::connect(const NimBLEAddress& address) {
    disconnect();

    Serial.println("MeshCore: Creating BLE client");

    client = NimBLEDevice::createClient();

    if (client == nullptr) {
        Serial.println("MeshCore: Client creation failed");
        return false;
    }

    if (!client->connect(address)) {
        Serial.println("MeshCore: BLE connection failed");
        disconnect();
        return false;
    }

    Serial.println("MeshCore: BLE connected");

    service = client->getService(SERVICE_UUID);

    if (service == nullptr) {
        Serial.println("MeshCore: UART service not found");
        disconnect();
        return false;
    }

    rx = service->getCharacteristic(RX_UUID);
    tx = service->getCharacteristic(TX_UUID);

    if (rx == nullptr || tx == nullptr) {
        Serial.println("MeshCore: Characteristics not found");
        disconnect();
        return false;
    }

    Serial.printf(
        "MeshCore: RX write=%d, RX write-no-response=%d\n",
        rx->canWrite(),
        rx->canWriteNoResponse()
    );

    if (!tx->canNotify() && !tx->canIndicate()) {
        Serial.println("MeshCore: TX cannot notify or indicate");
        disconnect();
        return false;
    }

    activeClient = this;

    if (!tx->subscribe(true, notificationCallback)) {
        Serial.println("MeshCore: Notification subscription failed");
        disconnect();
        return false;
    }

    Serial.println("MeshCore: Notifications subscribed");

    return true;
}

void MeshCoreClient::notificationCallback(
    NimBLERemoteCharacteristic* characteristic,
    uint8_t* data,
    size_t length,
    bool isNotify
) {
    if (activeClient == nullptr || data == nullptr || length == 0) {
        return;
    }

    std::vector<uint8_t> receivedData(data, data + length);

    if (activeClient->dataCallback) {
        activeClient->dataCallback(receivedData);
    }

    Serial.print("MeshCore RX: ");

    for (size_t i = 0; i < length; i++) {
        Serial.printf("%02X ", data[i]);
    }

    Serial.println();
}

void MeshCoreClient::setDataCallback(DataCallback callback) {
    dataCallback = callback;
}

bool MeshCoreClient::sendData(const std::vector<uint8_t>& data) {
    if (!isConnected() || rx == nullptr || data.empty()) {
        Serial.println("MeshCore: Invalid write state");
        return false;
    }

    if (rx->canWrite()) {
        Serial.println("MeshCore: Trying write with response");

        if (rx->writeValue(data.data(), data.size(), true)) {
            Serial.println("MeshCore: Write with response succeeded");
            return true;
        }

        Serial.println("MeshCore: Write with response failed");
    }

    if (rx->canWriteNoResponse()) {
        Serial.println("MeshCore: Trying write without response");

        if (rx->writeValue(data.data(), data.size(), false)) {
            Serial.println("MeshCore: Write without response succeeded");
            return true;
        }

        Serial.println("MeshCore: Write without response failed");
    }

    Serial.println("MeshCore: No supported write succeeded");
    return false;
}

void MeshCoreClient::disconnect() {
    if (activeClient == this) {
        activeClient = nullptr;
    }

    if (client != nullptr) {
        if (client->isConnected()) {
            client->disconnect();
        }

        NimBLEDevice::deleteClient(client);
        client = nullptr;
    }

    service = nullptr;
    rx = nullptr;
    tx = nullptr;
}

bool MeshCoreClient::isConnected() {
    return client != nullptr && client->isConnected();
}

// MeshCore menu entry point
void meshcoreMenu() {
    if (meshCoreClient.isConnected()) {
        std::vector<Option> connectedOptions;

        connectedOptions.push_back({"Disconnect", []() {
            meshCoreClient.disconnect();
            displaySuccess("MeshCore disconnected", true);
        }});

        loopOptions(connectedOptions);
        return;
    }

    displayTextLine("Scanning for devices...");

    if (!ble_scan_setup() || pBLEScan == nullptr) {
        displayError("BLE scan failed", true);
        return;
    }

    pBLEScan->clearResults();

    BLEScanResults results = pBLEScan->getResults(scanTime * 1000, false);
    pBLEScan->stop();

    std::vector<Option> deviceOptions;

    for (int i = 0; i < results.getCount(); i++) {
        const NimBLEAdvertisedDevice* device = results.getDevice(i);

        if (device == nullptr) {
            continue;
        }

        NimBLEAddress address = device->getAddress();
        String name = device->getName().c_str();

        if (name.isEmpty()) {
            name = address.toString().c_str();
        }

        deviceOptions.push_back({name.c_str(), [address]() {
            displayTextLine("Connecting...");

            if (!meshCoreClient.connect(address)) {
                displayError("Connection failed", true);
                return;
            }

            // MeshCore DeviceQuery, companion protocol version 3.
            if (!meshCoreClient.sendData(std::vector<uint8_t>{22, 3})) {
                meshCoreClient.disconnect();
                displayError("Handshake write failed", true);
                return;
            }

            displaySuccess("MeshCore connected", true);
        }});
    }

    pBLEScan->clearResults();

    if (deviceOptions.empty()) {
        displayError("No BLE devices found", true);
        return;
    }

    loopOptions(deviceOptions);
}
