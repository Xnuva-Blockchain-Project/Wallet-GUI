// SPDX-License-Identifier: MIT
#pragma once
#include <QWidget>
#include <QString>
#include <QSettings>
#include <array>
#include <functional>
#include <future>
#include <optional>
#include <utility>
#include <QElapsedTimer>
class QLabel;
class QCheckBox;
class QComboBox;
class QPushButton;
namespace xnuva::gui {
inline constexpr auto MINING_SETTING = "participation/cpuMining";
inline constexpr auto STAKING_SETTING = "participation/staking";
inline bool miningEnabled() { return QSettings{}.value(MINING_SETTING,false).toBool(); }
inline bool stakingEnabled() { return QSettings{}.value(STAKING_SETTING,false).toBool(); }
QString sessionDuration(qint64 seconds);
QWidget* participationOptions(QWidget* parent, QCheckBox*& mining, QCheckBox*& staking);
void saveParticipation(const QCheckBox* mining,const QCheckBox* staking);
void showShieldGuide(QWidget* parent);
QWidget* walletSelectorRow(QWidget* parent,QComboBox*& selector);
QString walletDisplayName(const QString& identity,const QString& fallback);
void saveWalletDisplayName(const QString& identity,const QString& name);
struct ShieldScope {
    QString wallet;
    bool loaded{false};
    bool masked{false};
    QString display_name;
    bool has_record{false};
    bool locked{false};
    bool operator==(const ShieldScope&) const = default;
};
struct ShieldSnapshot {
    QString status;
    QString detail;
    // Available, reserved, immature, pending, total, eligible stake.
    std::array<QString,6> amounts{};
    // Optional additional held value, included in total by the host.
    std::optional<QString> held_amount;
};
class ShieldPage final : public QWidget {
public:
    using Scope = std::function<ShieldScope()>;
    using Query = std::function<ShieldSnapshot(ShieldScope)>;
    ShieldPage(Scope scope, Query query, QWidget* parent);
    ~ShieldPage() override;
    void invalidate();
    void setLockControls(std::function<void()> unlock,std::function<void()> lock);
private:
    void tick();
    Scope m_scope;
    Query m_query;
    std::future<ShieldSnapshot> m_pending;
    std::optional<ShieldScope> m_current;
    std::optional<ShieldScope> m_requested;
    QElapsedTimer m_age;
    QLabel* m_status;
    QLabel* m_detail;
    QLabel* m_wallet;
    std::array<QLabel*,6> m_amounts{};
    QLabel* m_held_label;
    QLabel* m_held_amount;
    QPushButton* m_refresh;
    QPushButton* m_unlock;
    QPushButton* m_lock;
    std::function<void()> m_unlock_action;
    std::function<void()> m_lock_action;
};
}
