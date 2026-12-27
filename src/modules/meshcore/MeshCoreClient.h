#pragma once

#include <NimBLEDevice.h>

class MeshCoreClient {
public:
    bool connect(const NimBLEAddress& address);
    void disconnect();
    bool isConnected();

private:
    NimBLEClient* client = nullptr;
    NimBLERemoteService* service = nullptr;
    NimBLERemoteCharacteristic* rx = nullptr;
    NimBLERemoteCharacteristic* tx = nullptr;
};
