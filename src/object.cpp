#include <huxerui/mvc/object.h>

namespace huxerui::mvc {

namespace detail {

struct ObjectAccess {
  static void MarkSharedOwned(HxObject& object) noexcept {
    object.shared_owned_ = true;
  }

  static std::shared_ptr<bool> LivenessToken(const HxObject& object) noexcept {
    return object.liveness_token_;
  }

  static bool IsSharedOwned(const HxObject& object) noexcept {
    return object.shared_owned_;
  }
};

void MarkObjectSharedOwned(HxObject& object) noexcept {
  ObjectAccess::MarkSharedOwned(object);
}

std::shared_ptr<bool> GetObjectLivenessToken(const HxObject& object) noexcept {
  return ObjectAccess::LivenessToken(object);
}

bool IsObjectSharedOwned(const HxObject& object) noexcept {
  return ObjectAccess::IsSharedOwned(object);
}

} // namespace detail

HxObject::HxObject() : liveness_token_(std::make_shared<bool>(true)) {}

HxObject::~HxObject() {
  if (liveness_token_) {
    *liveness_token_ = false;
  }
}

} // namespace huxerui::mvc
