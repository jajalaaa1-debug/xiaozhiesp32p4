#ifndef CAMERA_H
#define CAMERA_H

#include <string>
#include <cstddef>
#include <cstdint>

enum class CameraPixelFormat {
    kUnknown,
    kRgb565,
    kRgb888,
    kYuyv,
    kGray,
};

struct CameraFrame {
    const uint8_t* data = nullptr;
    size_t len = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    CameraPixelFormat format = CameraPixelFormat::kUnknown;
};

class Camera {
public:
    virtual void SetExplainUrl(const std::string& url, const std::string& token) = 0;
    virtual bool Capture() = 0;
    virtual bool GetLastFrame(CameraFrame& frame) { return false; }
    virtual bool SetHMirror(bool enabled) = 0;
    virtual bool SetVFlip(bool enabled) = 0;
    virtual bool SetSwapBytes(bool enabled) { return false; }  // Optional, default no-op
    virtual std::string Explain(const std::string& question) = 0;
};

#endif // CAMERA_H
