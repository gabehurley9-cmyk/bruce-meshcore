#pragma once

#include <NimBLEDevice.h>
#include <functional>
#include <vector>
#include <cstdint>

class MeshCoreClient {
public:
    using DataCallback = std::function<void(
        const std::vector<uint8_t>&
    )>;

    bool connect(const NimBLEAddress& address);
    void disconnect();
    bool isConnected();

    void setDataCallback(DataCallback callback);

    bool sendData(const std::vector<uint8_t>& data);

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
