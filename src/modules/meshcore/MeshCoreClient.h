#pragma once

#include <NimBLEDevice.h>
#include <functional>
#include <vector>

class MeshCoreClient {
public:
    using DataCallback = std::function<void(
        const std::vector<uint8_t>&
    )>;

    bool connect(const NimBLEAddress& address);
    void disconnect();
    bool isConnected();

    void setDataCallback(DataCallback callback);

private:
    static void notificationCallback(
        NimBLERemoteCharacteristic* characteristic,
        uint8_t* data,
        size_t length,
        bool isNotify
    );

    NimBLEClient* client = nullptr;
    NimBLERemoteService* service = nullptr;
    NimBLERemoteCharacteristic* rx = nullptr;
    NimBLERemoteCharacteristic* tx = nullptr;

    DataCallback dataCallback;
};
