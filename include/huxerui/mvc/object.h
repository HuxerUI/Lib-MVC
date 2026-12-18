#pragma once

/// @file
/// @brief Shared ownership aliases, liveness-tracked base object, weak callback binding, and model signals.
///
/// Include <huxerui/mvc.h> or <huxerui/mvc/object.h> and link HuxerUI::MVC. Every view and controller in Lib-MVC
/// derives from HxObject and is allocated through HxMake<T>(...). Parent nodes hold strong HxRef<T> references to
/// children while children hold weak HxWeak<T> references to parents, preventing retain cycles.

#include <atomic>
#include <concepts>
#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace huxerui::mvc {

/// @brief Strong shared reference to a Lib-MVC object.
/// @tparam T Target type, typically derived from HxObject.
template <class T>
using HxRef = std::shared_ptr<T>;

/// @brief Non-owning weak reference to a Lib-MVC object.
/// @tparam T Target type, typically derived from HxObject.
template <class T>
using HxWeak = std::weak_ptr<T>;

namespace detail {
struct ObjectAccess;
} // namespace detail

/// @brief Base class for heap-owned Lib-MVC views, controllers, and observable objects.
///
/// Tracks both std::enable_shared_from_this ownership and a construction-time liveness token so weak callback
/// bindings created via HxWeakBind() remain safe even when registered inside a subclass constructor.
class HxObject : public std::enable_shared_from_this<HxObject> {
public:
  HxObject(const HxObject&) = delete;
  HxObject& operator=(const HxObject&) = delete;
  HxObject(HxObject&&) = delete;
  HxObject& operator=(HxObject&&) = delete;
  virtual ~HxObject();

  /// @brief Acquires a strong typed HxRef to this object.
  /// @tparam Derived Target type equal to or derived from HxObject.
  /// @return Strong reference sharing ownership of this object.
  /// @throws std::bad_weak_ptr If called before HxMake() finishes constructing this object.
  template <class Derived = HxObject>
    requires std::derived_from<Derived, HxObject>
  HxRef<Derived> RefFromThis() {
    return std::static_pointer_cast<Derived>(shared_from_this());
  }

  /// @brief Acquires a const strong typed HxRef to this object.
  /// @tparam Derived Target type equal to or derived from HxObject.
  /// @return Const strong reference sharing ownership of this object.
  /// @throws std::bad_weak_ptr If called before HxMake() finishes constructing this object.
  template <class Derived = HxObject>
    requires std::derived_from<Derived, HxObject>
  HxRef<const Derived> RefFromThis() const {
    return std::static_pointer_cast<const Derived>(shared_from_this());
  }

  /// @brief Acquires a non-owning typed HxWeak reference to this object.
  /// @tparam Derived Target type equal to or derived from HxObject.
  /// @return Weak reference that expires when this object is destroyed, or empty if not yet owned by HxRef.
  template <class Derived = HxObject>
    requires std::derived_from<Derived, HxObject>
  HxWeak<Derived> WeakFromThis() noexcept {
    if (auto strong = weak_from_this().lock()) {
      return std::static_pointer_cast<Derived>(std::move(strong));
    }
    return {};
  }

  /// @brief Acquires a const non-owning typed HxWeak reference to this object.
  /// @tparam Derived Target type equal to or derived from HxObject.
  /// @return Const weak reference that expires when this object is destroyed, or empty if not yet owned by HxRef.
  template <class Derived = HxObject>
    requires std::derived_from<Derived, HxObject>
  HxWeak<const Derived> WeakFromThis() const noexcept {
    if (auto strong = weak_from_this().lock()) {
      return std::static_pointer_cast<const Derived>(std::move(strong));
    }
    return {};
  }

protected:
  HxObject();

private:
  std::shared_ptr<bool> liveness_token_;
  bool shared_owned_ = false;

  friend struct detail::ObjectAccess;
};

namespace detail {

void MarkObjectSharedOwned(HxObject& object) noexcept;
std::shared_ptr<bool> GetObjectLivenessToken(const HxObject& object) noexcept;
bool IsObjectSharedOwned(const HxObject& object) noexcept;

} // namespace detail

/// @brief Allocates a Lib-MVC object managed by HxRef<T>.
///
/// Prefer HxMake<T>() over bare new so HxObject's shared-ownership tracking and weak callback bindings remain valid.
/// @tparam T Concrete object type to construct.
/// @tparam Args Constructor argument types forwarded to T.
/// @param args Arguments forwarded to T's constructor.
/// @return Strong reference owning the newly constructed object.
/// @code{.cpp}
/// auto label = huxerui::mvc::HxMake<huxerui::mvc::HxLabel>("Hello");
/// @endcode
template <class T, class... Args>
  requires std::constructible_from<T, Args...>
HxRef<T> HxMake(Args&&... args) {
  auto object = std::make_shared<T>(std::forward<Args>(args)...);
  if constexpr (std::derived_from<T, HxObject>) {
    detail::MarkObjectSharedOwned(*object);
  }
  return object;
}

/// @brief Binds a callable or member function to a raw HxObject pointer using weak liveness tracking.
///
/// The returned wrapper does not extend the receiver's lifetime. When invoked after the receiver has been destroyed,
/// the wrapper becomes a safe no-op (returning default-constructed Result for non-void return types). While executing,
/// a temporary strong reference keeps the receiver alive if owned by HxMake(). Safe to call inside subclass
/// constructors as well as after construction.
/// @tparam Receiver Concrete class derived from HxObject.
/// @tparam Callable Member function pointer on Receiver or callable taking (Receiver&, Args...).
/// @param receiver Non-null pointer to the target HxObject.
/// @param callable Member function pointer or lambda invoked when the receiver is alive.
/// @return Copyable functor suitable for view event setters and HxSignal connections.
/// @throws std::invalid_argument If receiver is null.
/// @code{.cpp}
/// button->SetOnClick(HxWeakBind(this, &ProfileController::OnSaveClicked));
/// @endcode
template <class Receiver, class Callable>
  requires std::derived_from<std::remove_const_t<Receiver>, HxObject>
auto HxWeakBind(Receiver* receiver, Callable&& callable) {
  if (receiver == nullptr) {
    throw std::invalid_argument("HuxerUI MVC weak binding receiver must not be null");
  }
  using DecayedCallable = std::decay_t<Callable>;
  std::weak_ptr<bool> weak_token = detail::GetObjectLivenessToken(*receiver);
  return [receiver, weak_token = std::move(weak_token),
          fn = DecayedCallable(std::forward<Callable>(callable))](auto&&... args) mutable {
    auto alive = weak_token.lock();
    if (!alive || !*alive) {
      if constexpr (std::is_member_function_pointer_v<DecayedCallable>) {
        using Result = std::invoke_result_t<DecayedCallable&, Receiver*, decltype(args)...>;
        if constexpr (!std::is_void_v<Result>) {
          return Result{};
        } else {
          return;
        }
      } else {
        using Result = std::invoke_result_t<DecayedCallable&, Receiver&, decltype(args)...>;
        if constexpr (!std::is_void_v<Result>) {
          return Result{};
        } else {
          return;
        }
      }
    }
    HxRef<const HxObject> keep_alive;
    if (detail::IsObjectSharedOwned(*receiver)) {
      keep_alive = receiver->weak_from_this().lock();
      if (!keep_alive) {
        if constexpr (std::is_member_function_pointer_v<DecayedCallable>) {
          using Result = std::invoke_result_t<DecayedCallable&, Receiver*, decltype(args)...>;
          if constexpr (!std::is_void_v<Result>) {
            return Result{};
          } else {
            return;
          }
        } else {
          using Result = std::invoke_result_t<DecayedCallable&, Receiver&, decltype(args)...>;
          if constexpr (!std::is_void_v<Result>) {
            return Result{};
          } else {
            return;
          }
        }
      }
    }
    if constexpr (std::is_member_function_pointer_v<DecayedCallable>) {
      return std::invoke(fn, receiver, std::forward<decltype(args)>(args)...);
    } else {
      return std::invoke(fn, *receiver, std::forward<decltype(args)>(args)...);
    }
  };
}

/// @brief Binds a callable or member function to an HxWeak<Receiver> handle.
///
/// The receiver is locked on each invocation and kept alive for the duration of the call. Expired receivers become
/// safe no-ops.
/// @tparam Receiver Target receiver type.
/// @tparam Callable Member function pointer on Receiver or callable taking (Receiver&, Args...).
/// @param weak_receiver Weak handle to the target receiver.
/// @param callable Member function pointer or lambda invoked while the receiver is alive.
/// @return Copyable functor suitable for event handlers.
template <class Receiver, class Callable>
auto HxWeakBind(HxWeak<Receiver> weak_receiver, Callable&& callable) {
  using DecayedCallable = std::decay_t<Callable>;
  return [weak = std::move(weak_receiver),
          fn = DecayedCallable(std::forward<Callable>(callable))](auto&&... args) mutable {
    auto receiver = weak.lock();
    if (!receiver) {
      if constexpr (std::is_member_function_pointer_v<DecayedCallable>) {
        using Result = std::invoke_result_t<DecayedCallable&, Receiver*, decltype(args)...>;
        if constexpr (!std::is_void_v<Result>) {
          return Result{};
        } else {
          return;
        }
      } else {
        using Result = std::invoke_result_t<DecayedCallable&, Receiver&, decltype(args)...>;
        if constexpr (!std::is_void_v<Result>) {
          return Result{};
        } else {
          return;
        }
      }
    }
    if constexpr (std::is_member_function_pointer_v<DecayedCallable>) {
      return std::invoke(fn, receiver.get(), std::forward<decltype(args)>(args)...);
    } else {
      return std::invoke(fn, *receiver, std::forward<decltype(args)>(args)...);
    }
  };
}

/// @brief Binds a callable or member function to an HxRef<Receiver> by downgrading it to HxWeak<Receiver>.
///
/// Prevents accidental retain cycles when binding callbacks from a strong local reference.
/// @tparam Receiver Target receiver type.
/// @tparam Callable Member function pointer on Receiver or callable taking (Receiver&, Args...).
/// @param receiver Strong reference downgraded to weak inside the returned functor.
/// @param callable Member function pointer or lambda invoked while the receiver is alive.
/// @return Copyable functor holding only a weak reference to receiver.
template <class Receiver, class Callable>
auto HxWeakBind(const HxRef<Receiver>& receiver, Callable&& callable) {
  return HxWeakBind(HxWeak<Receiver>(receiver), std::forward<Callable>(callable));
}

/// @brief Token representing one subscription in an HxSignal.
///
/// Destroying an HxConnection does not disconnect the slot; call Disconnect() explicitly or use HxScopedConnection.
class HxConnection final {
public:
  HxConnection() noexcept = default;
  HxConnection(const HxConnection&) = default;
  HxConnection(HxConnection&&) noexcept = default;
  HxConnection& operator=(const HxConnection&) = default;
  HxConnection& operator=(HxConnection&&) noexcept = default;
  ~HxConnection() = default;

  /// @brief Removes the associated listener from its owning signal if still connected.
  void Disconnect() const {
    if (disconnect_) {
      disconnect_();
    }
  }

  /// @brief Reports whether this token currently refers to an active connection.
  /// @return True when a disconnect action is attached and not yet triggered.
  bool IsConnected() const noexcept {
    return connected_ && *connected_;
  }

private:
  HxConnection(std::shared_ptr<bool> connected, std::function<void()> disconnect)
      : connected_(std::move(connected)), disconnect_(std::move(disconnect)) {}

  std::shared_ptr<bool> connected_;
  std::function<void()> disconnect_;

  template <class...>
  friend class HxSignal;
};

/// @brief RAII wrapper that automatically disconnects an HxConnection when destroyed.
class HxScopedConnection final {
public:
  HxScopedConnection() noexcept = default;

  /// @brief Takes ownership of an existing connection token.
  /// @param connection Connection disconnected when this guard is destroyed or reset.
  explicit HxScopedConnection(HxConnection connection) noexcept : connection_(std::move(connection)) {}

  HxScopedConnection(const HxScopedConnection&) = delete;
  HxScopedConnection& operator=(const HxScopedConnection&) = delete;
  HxScopedConnection(HxScopedConnection&& other) noexcept : connection_(std::exchange(other.connection_, {})) {}

  HxScopedConnection& operator=(HxScopedConnection&& other) noexcept {
    if (this != &other) {
      Reset();
      connection_ = std::exchange(other.connection_, {});
    }
    return *this;
  }

  ~HxScopedConnection() {
    Reset();
  }

  /// @brief Disconnects the owned connection, if any, and clears this guard.
  void Reset() noexcept {
    if (connection_.IsConnected()) {
      connection_.Disconnect();
    }
    connection_ = {};
  }

private:
  HxConnection connection_;
};

/// @brief Lightweight multicast signal for MVC model-to-controller notifications.
///
/// Supports direct callbacks as well as weak HxObject / HxWeak receivers whose expired slots are pruned automatically
/// on Emit(). Safe against reentrant connects or disconnects during emission.
/// @tparam Args Argument types forwarded to connected listeners on Emit().
/// @code{.cpp}
/// HxSignal<int> count_changed;
/// count_changed.Connect(this, &CounterController::OnCountChanged);
/// count_changed.Emit(42);
/// @endcode
template <class... Args>
class HxSignal final {
public:
  HxSignal() = default;
  HxSignal(const HxSignal&) = delete;
  HxSignal& operator=(const HxSignal&) = delete;
  HxSignal(HxSignal&&) noexcept = default;
  HxSignal& operator=(HxSignal&&) noexcept = default;
  ~HxSignal() = default;

  /// @brief Connects an arbitrary callback to this signal.
  /// @param callback Callable invoked on each Emit(). Empty callbacks are ignored.
  /// @return Connection token allowing manual disconnection.
  HxConnection Connect(std::function<void(Args...)> callback) {
    if (!callback) {
      return {};
    }
    return ConnectSlot(std::move(callback), {});
  }

  /// @brief Connects a member function or lambda bound weakly to a live HxObject receiver.
  /// @tparam Receiver Concrete class derived from HxObject.
  /// @tparam Callable Member function pointer or callable taking (Receiver&, Args...).
  /// @param receiver Non-null receiver pointer whose liveness controls slot lifetime.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  /// @return Connection token allowing manual disconnection before receiver destruction.
  /// @throws std::invalid_argument If receiver is null.
  template <class Receiver, class Callable>
    requires std::derived_from<std::remove_const_t<Receiver>, HxObject>
  HxConnection Connect(Receiver* receiver, Callable&& callable) {
    if (receiver == nullptr) {
      throw std::invalid_argument("HuxerUI MVC signal receiver must not be null");
    }
    std::weak_ptr<bool> token = detail::GetObjectLivenessToken(*receiver);
    auto bound = HxWeakBind(receiver, std::forward<Callable>(callable));
    return ConnectSlot(
        std::function<void(Args...)>(std::move(bound)),
        [token = std::move(token)]() noexcept {
          auto alive = token.lock();
          return !alive || !*alive;
        }
    );
  }

  /// @brief Connects a member function or lambda bound weakly to an HxWeak<Receiver>.
  /// @tparam Receiver Target receiver type.
  /// @tparam Callable Member function pointer or callable taking (Receiver&, Args...).
  /// @param receiver Weak handle whose expiration automatically removes the slot.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  /// @return Connection token allowing manual disconnection.
  template <class Receiver, class Callable>
  HxConnection Connect(HxWeak<Receiver> receiver, Callable&& callable) {
    auto bound = HxWeakBind(receiver, std::forward<Callable>(callable));
    return ConnectSlot(
        std::function<void(Args...)>(std::move(bound)),
        [weak = std::move(receiver)]() noexcept { return weak.expired(); }
    );
  }

  /// @brief Connects a member function or lambda by downgrading an HxRef<Receiver> to HxWeak<Receiver>.
  /// @tparam Receiver Target receiver type.
  /// @tparam Callable Member function pointer or callable taking (Receiver&, Args...).
  /// @param receiver Strong reference downgraded to weak inside the signal slot.
  /// @param callable Member function pointer or lambda invoked while receiver is alive.
  /// @return Connection token allowing manual disconnection.
  template <class Receiver, class Callable>
  HxConnection Connect(const HxRef<Receiver>& receiver, Callable&& callable) {
    return Connect(HxWeak<Receiver>(receiver), std::forward<Callable>(callable));
  }

  /// @brief Invokes all active listeners in registration order and prunes expired weak receivers.
  /// @param args Arguments delivered to every connected listener.
  void Emit(const Args&... args) {
    if (!state_) {
      return;
    }
    auto snapshot = state_->slots;
    bool has_expired = false;
    for (const auto& slot : snapshot) {
      if (!*slot->connected) {
        has_expired = true;
        continue;
      }
      if (slot->is_expired && slot->is_expired()) {
        *slot->connected = false;
        has_expired = true;
        continue;
      }
      slot->callback(args...);
    }
    if (has_expired) {
      Prune();
    }
  }

  /// @brief Disconnects and removes all listeners from this signal.
  void Clear() {
    if (!state_) {
      return;
    }
    for (const auto& slot : state_->slots) {
      *slot->connected = false;
    }
    state_->slots.clear();
  }

  /// @brief Returns the number of currently active listeners after pruning expired weak receivers.
  /// @return Count of live slots connected to this signal.
  std::size_t ListenerCount() {
    Prune();
    return state_ ? state_->slots.size() : 0;
  }

private:
  struct Slot {
    std::uint64_t id = 0;
    std::shared_ptr<bool> connected = std::make_shared<bool>(true);
    std::function<void(Args...)> callback;
    std::function<bool()> is_expired;
  };

  struct SignalData {
    std::uint64_t next_id = 1;
    std::vector<std::shared_ptr<Slot>> slots;
  };

  HxConnection ConnectSlot(std::function<void(Args...)> callback, std::function<bool()> is_expired) {
    if (!state_) {
      state_ = std::make_shared<SignalData>();
    }
    auto slot = std::make_shared<Slot>();
    slot->id = state_->next_id++;
    slot->callback = std::move(callback);
    slot->is_expired = std::move(is_expired);
    state_->slots.push_back(slot);

    std::weak_ptr<SignalData> weak_state = state_;
    const std::uint64_t slot_id = slot->id;
    auto connected = slot->connected;
    return HxConnection(connected, [weak_state = std::move(weak_state), slot_id, connected]() {
      *connected = false;
      if (auto data = weak_state.lock()) {
        std::erase_if(data->slots, [slot_id](const auto& entry) { return entry->id == slot_id; });
      }
    });
  }

  void Prune() {
    if (!state_) {
      return;
    }
    std::erase_if(state_->slots, [](const auto& slot) {
      if (!*slot->connected) {
        return true;
      }
      if (slot->is_expired && slot->is_expired()) {
        *slot->connected = false;
        return true;
      }
      return false;
    });
  }

  std::shared_ptr<SignalData> state_;
};

} // namespace huxerui::mvc
