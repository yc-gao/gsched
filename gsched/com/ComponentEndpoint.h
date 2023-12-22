#pragma once

#include "MessageLoop.h"

namespace gsched {
namespace com {

template <typename Protocol>
class ComponentEndpoint
    : public MessageLoop<Protocol, ComponentEndpoint<Protocol>> {
  using base_type = MessageLoop<Protocol, ComponentEndpoint<Protocol>>;

  using base_type::base_type;

public:
};

} // namespace com
} // namespace gsched
