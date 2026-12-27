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

    client = NimBLEDevice::createClient();

    if (client == nullptr || !client->connect(address)) {
        disconnect();
        return false;
    }

    service = client->getService(SERVICE_UUID);

    if (service == nullptr) {
        disconnect();
        return false;
    }

    rx = service->getCharacteristic(RX_UUID);
    tx = service->getCharacteristic(TX_UUID);

    if (rx == nullptr || tx == nullptr) {
        disconnect();
        return false;
    }

    if (!tx->canNotify() && !tx->canIndicate()) {
        disconnect();
        return false;
    }

    activeClient = this;

    if (!tx->subscribe(true, notificationCallback)) {
        disconnect();
        return false;
    }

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
        return false;
    }

    return rx->writeValue(data.data(), data.size(), true);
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

            // MeshCore DeviceQuery command, companion protocol version 3.
            if (!meshCoreClient.sendData(std::vector<uint8_t>{22, 3})) {
                meshCoreClient.disconnect();
                displayError("Handshake failed", true);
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
