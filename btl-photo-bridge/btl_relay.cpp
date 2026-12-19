// BTL Photo Printer Bridge - printer answers rewritten for the pass-through. See btl_relay.h.
// MIT License. Made for the BTL Photo Printer Bridge.
#include "btl_relay.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>

static std::string lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
static bool endsWith(const std::string& s, const char* e) { size_t n = strlen(e); return s.size() >= n && s.compare(s.size() - n, n, e) == 0; }

// The printer's own address, as it names itself: its IP on the bridge's network, a .local name,
// or an IPv6 address. Addresses on the internet (canon.com and so on) are left alone.
static bool printerHost(const std::string& hostIn) {
  std::string h = lower(hostIn);
  if (h.empty()) return false;
  if (h[0] == '[') return true;
  if (endsWith(h, ".local") || endsWith(h, ".local.")) return true;
  if (h.compare(0, 10, "192.168.4.") == 0) return true;
  return false;
}

// "ipps://192.168.4.2:443/ipp/print" -> "ipp://192.168.1.226:631/ipp/print"
static bool rewriteUri(const std::string& s, const std::string& host, uint16_t port, std::string& out) {
  size_t p = s.find("://");
  if (p == std::string::npos) return false;
  std::string scheme = lower(s.substr(0, p));
  std::string rest = s.substr(p + 3);
  size_t slash = rest.find('/');
  std::string auth = slash == std::string::npos ? rest : rest.substr(0, slash);
  std::string path = slash == std::string::npos ? "" : rest.substr(slash);
  size_t at = auth.rfind('@');
  if (at != std::string::npos) auth = auth.substr(at + 1);
  std::string h;
  if (!auth.empty() && auth[0] == '[') { size_t e = auth.find(']'); h = e == std::string::npos ? auth : auth.substr(0, e + 1); }
  else { size_t c = auth.find(':'); h = c == std::string::npos ? auth : auth.substr(0, c); }
  if (!printerHost(h)) return false;
  const char* ns;
  if (scheme == "ipp" || scheme == "ipps") ns = "ipp";
  else if (scheme == "http" || scheme == "https") ns = "http";
  else return false;
  char portTxt[8]; snprintf(portTxt, sizeof(portTxt), "%u", (unsigned)port);
  out = std::string(ns) + "://" + host + ":" + portTxt + path;
  return out != s;
}

int relayRewriteIpp(const uint8_t* in, size_t n, std::vector<uint8_t>& out,
                    const std::string& host, uint16_t port, const std::string& node,
                    std::string* firstOld, std::string* firstNew) {
  out.clear();
  if (n < 9) { out.assign(in, in + n); return 0; }
  out.reserve(n + 256);
  out.insert(out.end(), in, in + 8);
  std::string name;
  int changed = 0;
  size_t i = 8;
  while (i < n) {
    uint8_t t = in[i];
    if (t < 0x10) {                                       // a group tag
      out.push_back(t); i++;
      if (t == 0x03) { out.insert(out.end(), in + i, in + n); return changed; }   // end of attributes, then any document data
      continue;
    }
    if (i + 3 > n) goto bad;
    {
      size_t nl = (size_t)in[i + 1] << 8 | in[i + 2];
      if (i + 3 + nl + 2 > n) goto bad;
      const uint8_t* nm = in + i + 3;
      size_t vl = (size_t)in[i + 3 + nl] << 8 | in[i + 4 + nl];
      const uint8_t* v = in + i + 5 + nl;
      if (v + vl > in + n) goto bad;
      if (nl) name.assign((const char*)nm, nl);
      std::string val((const char*)v, vl), nv = val;
      if (t == 0x45) {                                    // uri
        if (name == "printer-uuid") {
          if (node.size() == 12 && val.size() == 45 && lower(val.substr(0, 9)) == "urn:uuid:") nv = val.substr(0, 33) + node;
        } else {
          std::string r;
          if (rewriteUri(val, host, port, r)) {
            nv = r;
            if (firstOld && firstOld->empty()) { *firstOld = val; if (firstNew) *firstNew = r; }
          }
        }
      } else if (t == 0x44 && name == "uri-security-supported" && val != "none") {
        nv = "none";                                      // the bridge speaks plain IPP, so no TLS on its address
      }
      if (nv != val) changed++;
      if (nv.size() > 0xFFFF) nv = val;
      out.push_back(t);
      out.push_back((uint8_t)(nl >> 8)); out.push_back((uint8_t)nl);
      out.insert(out.end(), nm, nm + nl);
      out.push_back((uint8_t)(nv.size() >> 8)); out.push_back((uint8_t)nv.size());
      out.insert(out.end(), nv.begin(), nv.end());
      i += 5 + nl + vl;
    }
  }
  return changed;
bad:                                                      // not what we expected: hand it on untouched
  out.assign(in, in + n);
  return 0;
}

// ------------------------------------------------------------------ the stream of answers
static bool flushOut(std::vector<uint8_t>& o, RelaySink sink, void* ctx) {
  if (o.empty()) return true;
  bool ok = sink(ctx, o.data(), o.size());
  o.clear();
  return ok;
}
static void put(std::vector<uint8_t>& o, const void* p, size_t n) { o.insert(o.end(), (const uint8_t*)p, (const uint8_t*)p + n); }
static void put(std::vector<uint8_t>& o, const std::string& s) { put(o, s.data(), s.size()); }
static void putChunk(std::vector<uint8_t>& o, const std::vector<uint8_t>& b, bool crlf) {
  if (b.empty()) return;
  char h[16]; snprintf(h, sizeof(h), "%zx\r\n", b.size());
  put(o, h, strlen(h)); put(o, b.data(), b.size());
  if (crlf) put(o, "\r\n", 2);
}

bool RelayAnswers::startBody(RelaySink, void*) {
  answers++;
  std::string lh = lower(hdr_);
  int code = 0;
  if (lh.compare(0, 5, "http/") == 0) { size_t sp = lh.find(' '); if (sp != std::string::npos) code = atoi(lh.c_str() + sp + 1); }
  auto header = [&](const char* key, std::string& val) -> bool {
    std::string k = std::string("\r\n") + key + ":";
    size_t p = lh.find(k);
    if (p == std::string::npos) return false;
    p += k.size();
    size_t e = lh.find("\r\n", p);
    val = lh.substr(p, e - p);
    while (!val.empty() && (val[0] == ' ' || val[0] == '\t')) val.erase(0, 1);
    return true;
  };
  std::string cl, te, ct;
  bool hasLen = header("content-length", cl), chunked = header("transfer-encoding", te) && te.find("chunked") != std::string::npos;
  bool ipp = header("content-type", ct) && ct.find("application/ipp") != std::string::npos;
  ck_ = CK_SIZE; ckLeft_ = 0; trailLine_ = 0;
  if ((code >= 100 && code < 200) || code == 204 || code == 304) { put(rawOut_, hdr_); hdr_.clear(); st_ = HDR; return true; }
  if (chunked) {
    if (ipp) { body_.clear(); st_ = BUF_CHUNKED; }
    else { put(rawOut_, hdr_); hdr_.clear(); st_ = RAW_CHUNKED; }
    return true;
  }
  if (hasLen) {
    left_ = (size_t)strtoul(cl.c_str(), nullptr, 10);
    if (!left_) { put(rawOut_, hdr_); hdr_.clear(); st_ = HDR; return true; }
    if (ipp && left_ <= maxBody_) { body_.clear(); body_.reserve(left_); st_ = BUF_LEN; return true; }
    put(rawOut_, hdr_); hdr_.clear(); st_ = RAW_LEN;
    return true;
  }
  put(rawOut_, hdr_); hdr_.clear(); st_ = PASS;        // no length given: the answer runs until the printer closes
  return true;
}

bool RelayAnswers::sendRewritten(RelaySink, void*) {
  std::vector<uint8_t> out;
  rewrites += relayRewriteIpp(body_.data(), body_.size(), out, host_, port_, node_, &firstOld, &firstNew);
  // headers without the old framing, then the new length
  std::string h;
  size_t p = 0;
  while (p < hdr_.size()) {
    size_t e = hdr_.find("\r\n", p);
    if (e == std::string::npos) e = hdr_.size();
    std::string line = hdr_.substr(p, e - p);
    std::string ll = lower(line);
    if (!line.empty() && ll.compare(0, 15, "content-length:") != 0 && ll.compare(0, 18, "transfer-encoding:") != 0) h += line + "\r\n";
    p = e + 2;
  }
  char cl[40]; snprintf(cl, sizeof(cl), "Content-Length: %zu\r\n\r\n", out.size());
  h += cl;
  put(rawOut_, h); put(rawOut_, out.data(), out.size());
  hdr_.clear(); body_.clear(); st_ = HDR;
  return true;
}

bool RelayAnswers::feed(const uint8_t* p, size_t n, RelaySink sink, void* ctx) {
  size_t i = 0;
  while (i < n) {
    if (rawOut_.size() > 8192 && !flushOut(rawOut_, sink, ctx)) return false;
    switch (st_) {
      case PASS:
        put(rawOut_, p + i, n - i); i = n;
        break;
      case HDR: {
        hdr_.push_back((char)p[i++]);
        if ((hdr_.size() == 5 && lower(hdr_) != "http/") || hdr_.size() > 8192) {
          gaveUp = true; put(rawOut_, hdr_); hdr_.clear(); st_ = PASS; break;
        }
        if (hdr_.size() >= 4 && hdr_.compare(hdr_.size() - 4, 4, "\r\n\r\n") == 0) startBody(sink, ctx);
        break;
      }
      case RAW_LEN: case BUF_LEN: {
        size_t k = left_ < n - i ? left_ : n - i;
        if (st_ == RAW_LEN) put(rawOut_, p + i, k); else body_.insert(body_.end(), p + i, p + i + k);
        i += k; left_ -= k;
        if (!left_) { if (st_ == BUF_LEN) sendRewritten(sink, ctx); else st_ = HDR; }
        break;
      }
      case RAW_CHUNKED: case BUF_CHUNKED: {
        bool keep = st_ == BUF_CHUNKED;
        if (ck_ == CK_DATA) {                             // chunk data in bulk
          size_t k = ckLeft_ < n - i ? ckLeft_ : n - i;
          if (keep) body_.insert(body_.end(), p + i, p + i + k); else put(rawOut_, p + i, k);
          i += k; ckLeft_ -= k;
          if (!ckLeft_) ck_ = CK_DATA_CR;
          if (keep && body_.size() > maxBody_) {          // too big to hold: send what we have unchanged and pass the rest
            put(rawOut_, hdr_); hdr_.clear();
            putChunk(rawOut_, body_, ckLeft_ > 0);
            if (ckLeft_ > 0) { char h[16]; snprintf(h, sizeof(h), "%zx\r\n", ckLeft_); put(rawOut_, h, strlen(h)); }
            body_.clear(); st_ = RAW_CHUNKED;
          }
          break;
        }
        uint8_t c = p[i++];
        if (!keep) rawOut_.push_back(c);
        bool bad = false, done = false;
        switch (ck_) {
          case CK_SIZE:
            if (isxdigit(c)) ckLeft_ = ckLeft_ * 16 + (isdigit(c) ? c - '0' : (tolower(c) - 'a' + 10));
            else if (c == ';' || c == ' ' || c == '\t') ck_ = CK_EXT;
            else if (c == '\r') ck_ = CK_SIZE_LF;
            else bad = true;
            break;
          case CK_EXT: if (c == '\r') ck_ = CK_SIZE_LF; break;
          case CK_SIZE_LF:
            if (c != '\n') { bad = true; break; }
            if (ckLeft_) ck_ = CK_DATA; else { ck_ = CK_TRAIL; trailLine_ = 0; }
            break;
          case CK_DATA_CR: if (c == '\r') ck_ = CK_DATA_LF; else bad = true; break;
          case CK_DATA_LF: if (c == '\n') { ck_ = CK_SIZE; ckLeft_ = 0; } else bad = true; break;
          case CK_TRAIL: if (c == '\r') ck_ = CK_TRAIL_LF; else trailLine_++; break;
          case CK_TRAIL_LF:
            if (c != '\n') { bad = true; break; }
            if (trailLine_ == 0) done = true; else { trailLine_ = 0; ck_ = CK_TRAIL; }
            break;
          default: break;
        }
        if (bad) {                                        // not proper chunks: stop interpreting, pass everything on
          gaveUp = true;
          if (keep) { put(rawOut_, hdr_); hdr_.clear(); putChunk(rawOut_, body_, false); body_.clear(); rawOut_.push_back(c); }
          st_ = PASS;
        } else if (done) {
          if (keep) sendRewritten(sink, ctx); else st_ = HDR;
        }
        break;
      }
    }
  }
  return flushOut(rawOut_, sink, ctx);
}

bool RelayAnswers::finish(RelaySink sink, void* ctx) {
  if (st_ == HDR && !hdr_.empty()) put(rawOut_, hdr_);
  else if (st_ == BUF_LEN) { put(rawOut_, hdr_); put(rawOut_, body_.data(), body_.size()); }
  else if (st_ == BUF_CHUNKED) { put(rawOut_, hdr_); putChunk(rawOut_, body_, true); }
  hdr_.clear(); body_.clear(); st_ = HDR;
  return flushOut(rawOut_, sink, ctx);
}
