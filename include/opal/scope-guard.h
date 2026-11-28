#pragma once

#include "opal/defines.h"
#include "opal/type-traits.h"

namespace Opal
{

/**
 * Runs a function when it goes out of scope, unless dismissed first. Use it to undo work that a later step can fail after: make
 * the guard right after the work, and dismiss it once the function has reached the point where the work is kept.
 *
 *     auto remove_temp = Opal::MakeScopeGuard([&] { (void)DeleteFile(temp_path); });
 *     OPAL_TRY(WriteFile(temp_path, data));
 *     OPAL_TRY(MoveFile(temp_path, path));
 *     remove_temp.Dismiss();
 *
 * For work that is undone on every path, OPAL_DEFER says the same in one line. A guard can be moved, which hands the duty to run
 * the function to the destination, but not copied.
 */
template <typename F>
class [[nodiscard]] ScopeGuard
{
public:
    explicit ScopeGuard(F function) noexcept : m_function(Move(function)) {}

    ScopeGuard(ScopeGuard&& other) noexcept : m_function(Move(other.m_function)), m_is_active(other.m_is_active)
    {
        other.m_is_active = false;
    }

    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
    ScopeGuard& operator=(ScopeGuard&&) = delete;

    ~ScopeGuard()
    {
        if (m_is_active)
        {
            m_function();
        }
    }

    /** Keep the function from running. */
    void Dismiss() noexcept { m_is_active = false; }

    /** @return Whether the function will still run when the guard goes out of scope. */
    [[nodiscard]] bool IsActive() const noexcept { return m_is_active; }

private:
    F m_function;
    bool m_is_active = true;
};

/**
 * Make a guard that runs a function when it goes out of scope.
 * @param function What to run. It is moved into the guard.
 * @return The guard, which has to be kept in a variable: a guard that is not kept runs the function at once.
 */
template <typename F>
[[nodiscard]] ScopeGuard<typename Decay<F>::Type> MakeScopeGuard(F&& function) noexcept
{
    return ScopeGuard<typename Decay<F>::Type>(Forward<F>(function));
}

namespace Impl
{
struct DeferTag
{
};

template <typename F>
ScopeGuard<typename Decay<F>::Type> operator+(DeferTag, F&& function) noexcept
{
    return ScopeGuard<typename Decay<F>::Type>(Forward<F>(function));
}
}  // namespace Impl

}  // namespace Opal

/**
 * Run a block when the enclosing scope ends, on every path out of it. Blocks in one scope run in the reverse of the order they
 * were written in. The block captures by reference. The guard is named after the line it is on, so a line holds one at most.
 *
 *     FILE* file = fopen(path, "rb");
 *     if (file == nullptr) { return ErrorCode::OSFailure; }
 *     OPAL_DEFER { fclose(file); };
 */
#define OPAL_DEFER [[maybe_unused]] const auto OPAL_CONCAT(opal_defer_, __LINE__) = ::Opal::Impl::DeferTag{} + [&]() noexcept -> void
