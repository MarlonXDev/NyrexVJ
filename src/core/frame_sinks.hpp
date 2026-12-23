#pragma once

#include "core/frame_sender.hpp"
#include "core/ndi_sender.hpp"
#include "core/omt_sender.hpp"

#include <string>

namespace nvj {

class NdiFrameSink : public FrameSink {
public:
    explicit NdiFrameSink(std::string name) : name_(std::move(name)) {}
    bool open(std::string& error) override;
    void close() override;
    int receivers() override;
    bool load(const FrameView& view) override;
    void transmit() override;

private:
    std::string name_;
    NdiSender sender_;
};

class OmtFrameSink : public FrameSink {
public:
    OmtFrameSink(std::string name, int quality) : name_(std::move(name)), quality_(quality) {}
    bool open(std::string& error) override;
    void close() override;
    int receivers() override;
    std::string address() override;
    bool load(const FrameView& view) override;
    void transmit() override;

private:
    std::string name_;
    int quality_ = 0;
    OmtSender sender_;
};

}
