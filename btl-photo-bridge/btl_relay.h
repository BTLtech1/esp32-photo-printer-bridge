// BTL Photo Printer Bridge - printer answers rewritten for the pass-through.
//
// A computer on the home Wi-Fi prints to the bridge, which passes everything to the SELPHY on the
// bridge's own network. The printer's answers name the printer's own address (192.168.4.x), which
// the computer can't reach, so it would send the photo there and fail. This rewrites those
// addresses to the bridge's, so the computer sends everything back through the bridge.
//
// Only the printer's IPP answers are changed; everything else passes through byte for byte.
// Kept free of Arduino code so it can be tested on a computer.
//
// MIT License. Made for the BTL Photo Printer Bridge.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>

// Where rewritten bytes go. Returns false if sending failed.
typedef bool (*RelaySink)(void* ctx, const uint8_t* p, size_t n);

// Rewrites one IPP message (the body of an answer). Returns the number of values changed.
//   bridgeHost: the bridge's address as the computer sees it, e.g. "192.168.1.226"
//   bridgePort: the port the computer printed to (631)
//   nodeId:     12 hex digits put at the end of the printer's uuid, so the computer sees the
//               bridge's copy of the printer as its own device ("" = leave the uuid alone)
int relayRewriteIpp(const uint8_t* in, size_t n, std::vector<uint8_t>& out,
                    const std::string& bridgeHost, uint16_t bridgePort, const std::string& nodeId,
                    std::string* firstOld = nullptr, std::string* firstNew = nullptr);

// Follows the printer's HTTP answers as they stream past and rewrites the IPP ones.
class RelayAnswers {
public:
  RelayAnswers(const std::string& bridgeHost, uint16_t bridgePort, const std::string& nodeId, size_t maxBody = 65536)
    : host_(bridgeHost), port_(bridgePort), node_(nodeId), maxBody_(maxBody) {}
  bool feed(const uint8_t* p, size_t n, RelaySink sink, void* ctx);   // false = sending failed
  bool finish(RelaySink sink, void* ctx);                             // the printer closed: send what's held
  int rewrites = 0;          // values changed so far
  int answers = 0;           // answers seen
  bool gaveUp = false;       // something didn't look like HTTP: the rest passed through untouched
  std::string firstOld, firstNew;   // the first address changed, for the log
private:
  enum St { HDR, RAW_LEN, RAW_CHUNKED, BUF_LEN, BUF_CHUNKED, PASS } st_ = HDR;
  bool startBody(RelaySink sink, void* ctx);
  bool sendRewritten(RelaySink sink, void* ctx);
  bool chunkByte(uint8_t c, bool keep, RelaySink sink, void* ctx, bool& done);
  std::string host_; uint16_t port_; std::string node_; size_t maxBody_;
  std::string hdr_;                 // headers of the current answer
  std::vector<uint8_t> body_;       // a held IPP body
  size_t left_ = 0;                 // bytes left in a length-framed body
  // chunked framing
  enum Ck { CK_SIZE, CK_EXT, CK_SIZE_LF, CK_DATA, CK_DATA_CR, CK_DATA_LF, CK_TRAIL, CK_TRAIL_LF } ck_ = CK_SIZE;
  size_t ckLeft_ = 0; bool ckLast_ = false; size_t trailLine_ = 0;
  std::vector<uint8_t> rawOut_;     // passthrough bytes gathered before sending
};
