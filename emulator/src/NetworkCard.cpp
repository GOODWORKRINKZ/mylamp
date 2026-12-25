#include "NetworkCard.h"

#include <Arduino.h>
#include <esp_netif.h>
#include <esp_system.h>

#include "AppConfig.h"

// Arduino core, WiFiGeneric.cpp: starts lwIP and the event loop, which Wi-Fi does otherwise.
extern bool tcpipInit();

namespace lamp::emulator {

namespace {

// The OpenCores Ethernet MAC. The real chip has nothing of the kind at this address.
constexpr uintptr_t kCardBase = 0x600CD000;
constexpr uintptr_t kModeRegister = 0x00;
constexpr uintptr_t kOutgoingCountRegister = 0x20;
constexpr uintptr_t kSlotsOffset = 0x400;

constexpr uint32_t kReceive = 1U << 0;
constexpr uint32_t kTransmit = 1U << 1;
constexpr uint32_t kTakeEveryFrame = 1U << 5;
constexpr uint32_t kReset = 1U << 11;

// The upper half of a slot's control word is the length of the frame in it.
constexpr uint32_t kSlotBelongsToCard = 1U << 15;
constexpr uint32_t kLastSlot = 1U << 13;
constexpr uint32_t kPadShortFrame = 1U << 12;
constexpr uint32_t kLengthShift = 16;

constexpr size_t kIncomingSlots = 8;
constexpr size_t kFrameBytes = 1600;
constexpr uint32_t kTaskStackBytes = 3072;

struct Slot {
  volatile uint32_t control;
  volatile uint32_t frame;
};

struct Card {
  esp_netif_driver_base_t base;  // esp_netif expects it to come first
  uint8_t outgoing[kFrameBytes];
  uint8_t incoming[kIncomingSlots][kFrameBytes];
};

Card* g_card = nullptr;
uint8_t g_mac[6] = {0x52, 0x54, 0x00, 0x12, 0x34, 0x56};

volatile uint32_t& cardRegister(uintptr_t offset) {
  return *reinterpret_cast<volatile uint32_t*>(kCardBase + offset);
}

Slot& outgoingSlot() {
  return *reinterpret_cast<Slot*>(kCardBase + kSlotsOffset);
}

Slot& incomingSlot(size_t index) {
  return reinterpret_cast<Slot*>(kCardBase + kSlotsOffset)[1 + index];
}

uint32_t addressOf(const uint8_t* frame) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(frame));
}

void offerIncomingSlot(size_t index) {
  const uint32_t last = index + 1 == kIncomingSlots ? kLastSlot : 0;
  incomingSlot(index).control = kSlotBelongsToCard | last;
}

esp_err_t transmitFrame(void*, void* frame, size_t length) {
  if (length > kFrameBytes) {
    return ESP_ERR_INVALID_SIZE;
  }
  memcpy(g_card->outgoing, frame, length);
  // The emulator sends the frame before this write returns.
  outgoingSlot().control =
      (length << kLengthShift) | kSlotBelongsToCard | kLastSlot | kPadShortFrame;
  return ESP_OK;
}

void freeFrame(void*, void* frame) {
  free(frame);
}

esp_err_t attachToNetif(esp_netif_t* netif, void* card) {
  g_card->base.netif = netif;
  esp_netif_driver_ifconfig_t driver = {};
  driver.handle = card;
  driver.transmit = transmitFrame;
  driver.driver_free_rx_buffer = freeFrame;
  return esp_netif_set_driver_config(netif, &driver);
}

void takeFrame(size_t index) {
  const size_t length = incomingSlot(index).control >> kLengthShift;
  uint8_t* frame = static_cast<uint8_t*>(malloc(length));
  if (frame != nullptr) {
    memcpy(frame, g_card->incoming[index], length);
  }
  offerIncomingSlot(index);
  if (frame != nullptr) {
    esp_netif_receive(g_card->base.netif, frame, length, nullptr);
  }
}

void runCard(void*) {
  size_t next = 0;
  for (;;) {
    while ((incomingSlot(next).control & kSlotBelongsToCard) == 0) {
      takeFrame(next);
      next = (next + 1) % kIncomingSlots;
    }
    vTaskDelay(1);
  }
}

void startCard() {
  cardRegister(kModeRegister) = kReset;
  cardRegister(kModeRegister) = 0;
  cardRegister(kOutgoingCountRegister) = 1;
  outgoingSlot().control = 0;
  outgoingSlot().frame = addressOf(g_card->outgoing);
  for (size_t i = 0; i < kIncomingSlots; ++i) {
    incomingSlot(i).frame = addressOf(g_card->incoming[i]);
    offerIncomingSlot(i);
  }
  cardRegister(kModeRegister) = kTakeEveryFrame | kTransmit | kReceive;
}

// The card stays on when the chip restarts, and would go on putting frames into what is by
// then the memory of the next firmware.
void stopCard() {
  cardRegister(kModeRegister) = 0;
}

}  // namespace

void plugInNetworkCard() {
  if (g_card != nullptr) {
    return;
  }
  tcpipInit();
  g_card = static_cast<Card*>(calloc(1, sizeof(Card)));
  g_card->base.post_attach = attachToNetif;

  esp_netif_config_t config = ESP_NETIF_DEFAULT_ETH();
  esp_netif_t* netif = esp_netif_new(&config);
  esp_netif_attach(netif, g_card);
  esp_netif_set_mac(netif, g_mac);
  startCard();
  esp_register_shutdown_handler(stopCard);
  xTaskCreate(runCard, "card", kTaskStackBytes, nullptr, configMAX_PRIORITIES - 5, nullptr);
  esp_netif_action_start(netif, nullptr, 0, nullptr);
  esp_netif_set_hostname(netif, config::kHostName);
  esp_netif_action_connected(netif, nullptr, 0, nullptr);
}

std::string networkCardAddress() {
  esp_netif_ip_info_t info = {};
  if (g_card == nullptr || esp_netif_get_ip_info(g_card->base.netif, &info) != ESP_OK ||
      info.ip.addr == 0) {
    return "";
  }
  return IPAddress(info.ip.addr).toString().c_str();
}

}  // namespace lamp::emulator
