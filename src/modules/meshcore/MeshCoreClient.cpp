#include "MeshCoreClient.h"
#include <Arduino.h>

namespace {
    constexpr char SERVICE_UUID[] =
        "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";

    constexpr char RX_UUID[] =
        "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";

    constexpr char TX_UUID[] =
        "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";

    MeshCoreClient* activeClient = nullptr;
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
}

void MeshCoreClient::setDataCallback(DataCallback callback) {
    dataCallback = callback;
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
