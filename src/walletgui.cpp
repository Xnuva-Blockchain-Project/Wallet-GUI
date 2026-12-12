// SPDX-License-Identifier: MIT
#include "walletgui.h"
#include <QCheckBox>
#include <QComboBox>
#include <QCryptographicHash>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QFontDatabase>
#include <QIcon>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>
#include <chrono>
namespace xnuva::gui {
static QString T(const char* text) { return QCoreApplication::translate("WalletGui",text); }
QString sessionDuration(qint64 seconds) {
    return QStringLiteral("%1:%2:%3").arg(seconds/3600,2,10,QLatin1Char('0'))
        .arg(seconds/60%60,2,10,QLatin1Char('0')).arg(seconds%60,2,10,QLatin1Char('0'));
}
QWidget* participationOptions(QWidget* parent,QCheckBox*& mining,QCheckBox*& staking) {
    auto* page=new QWidget(parent);
    auto* layout=new QVBoxLayout(page);
    auto* intro=new QLabel(T("Choose whether to show mining and staking controls. Neither feature starts automatically."),page);
    intro->setWordWrap(true); layout->addWidget(intro);
    mining=new QCheckBox(T("Enable CPU mining"),page);
    staking=new QCheckBox(T("Enable staking"),page);
    mining->setObjectName("enableCpuMining"); staking->setObjectName("enableStaking");
    mining->setChecked(miningEnabled()); staking->setChecked(stakingEnabled());
    layout->addWidget(mining); layout->addWidget(staking);
    auto* note=new QLabel(T("Mining uses computer resources. Staking uses eligible holdings. Rewards are not guaranteed. Turning a feature off requests a safe stop. These preferences affect this GUI only."),page);
    note->setWordWrap(true); layout->addWidget(note); layout->addStretch();
    return page;
}
void saveParticipation(const QCheckBox* mining,const QCheckBox* staking) {
    if (!mining || !staking) return;
    QSettings settings;
    settings.setValue(MINING_SETTING,mining->isChecked());
    settings.setValue(STAKING_SETTING,staking->isChecked());
    settings.sync();
}
static QString aliasKey(const QString& identity) {
    return QStringLiteral("walletDisplayNames/")+QString::fromLatin1(QCryptographicHash::hash(identity.toUtf8(),QCryptographicHash::Sha256).toHex());
}
QString walletDisplayName(const QString& identity,const QString& fallback) {
    const auto alias=QSettings{}.value(aliasKey(identity)).toString().trimmed();
    return alias.isEmpty()?fallback:alias;
}
void saveWalletDisplayName(const QString& identity,const QString& name) {
    QSettings settings;
    if(name.trimmed().isEmpty()) settings.remove(aliasKey(identity));
    else settings.setValue(aliasKey(identity),name.trimmed());
    settings.sync();
}
QWidget* walletSelectorRow(QWidget* parent,QComboBox*& selector) {
    auto* row=new QWidget(parent);
    row->setObjectName("walletSelectorRow");
    auto* layout=new QHBoxLayout(row);
    layout->setContentsMargins(8,4,8,4);
    layout->addStretch(1);
    auto* label=new QLabel(T("Wallet:"),row);
    selector=new QComboBox(row);
    selector->setObjectName("walletSelector");
    selector->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    selector->setMinimumContentsLength(20);
    selector->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
    selector->setMaxVisibleItems(15);
    label->setBuddy(selector);
    layout->addWidget(label); layout->addWidget(selector);
    return row;
}
void showShieldGuide(QWidget* parent) {
    QDialog dialog(parent); dialog.setWindowTitle(T("Quantum Shield Guide"));
    auto* layout=new QVBoxLayout(&dialog);
    auto* guide=new QTextBrowser(&dialog); guide->setOpenExternalLinks(false);
    guide->setOpenLinks(false);
    auto* heading=new QLabel(&dialog);
    heading->setPixmap(QIcon(QStringLiteral(":/icons/tx_protected_stake")).pixmap(32,32));
    layout->addWidget(heading);
    const auto section=[](const char* title,const char* body) {
        return QStringLiteral("<h3>%1</h3><p>%2</p>").arg(T(title).toHtmlEscaped(),T(body).toHtmlEscaped());
    };
    guide->setHtml(QStringLiteral("<h2>%1</h2>").arg(T("Quantum Shield").toHtmlEscaped())+
        section("What is it?","Extra cryptographic protection designed to resist future quantum computers. No system guarantees absolute security.")+
        section("Are my coins protected?","Ordinary coins are not automatically protected. Check the network status and verified protected balance. A wallet name or available cryptographic provider alone does not establish protection.")+
        section("Understanding your balances","Available means verified, unreserved holdings. Reserved means set aside or subject to a pending spend. Immature means subject to spend-maturity rules. Pending means unconfirmed incoming funds. Total is the sum of these four amounts.")+
        section("Can I stake protected coins?","Eligible stake is a separate measure and is not added to your total. Coins can be available while still waiting to mature for staking. Enable staking in Options only if you want to participate. Qualification mode is for testing only.")+
        section("Receiving and sending","Protected receiving, spending and conversion require explicit network and wallet support. Do not use experimental controls with real funds. Production instructions will be available when these functions are qualified.")+
        section("Backups and recovery","Keep your wallet backup and passphrase safe. Protected holdings require the relevant protected key records. Verify recovery before relying on any backup.")+
        section("Why is my balance unavailable?","The wallet may be locked, busy, missing a protected record or not fully reconciled. Unavailable is not zero. Unlock using normal wallet controls only if you choose to, then refresh."));
    layout->addWidget(guide);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Close,&dialog);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    layout->addWidget(buttons); dialog.resize(650,550); dialog.exec();
}
ShieldPage::ShieldPage(Scope scope,Query query,QWidget* parent):
    QWidget(parent),m_scope(std::move(scope)),m_query(std::move(query)) {
    auto* layout=new QVBoxLayout(this);
    auto* title=new QLabel(T("Quantum Shield"),this);
    auto font=title->font(); font.setBold(true); font.setPointSize(font.pointSize()+3); title->setFont(font);
    layout->addWidget(title);
    m_status=new QLabel(this); m_status->setWordWrap(true); m_status->setTextFormat(Qt::PlainText);
    m_status->setObjectName("shieldNetworkStatus"); layout->addWidget(m_status);
    m_wallet=new QLabel(this); m_wallet->setTextFormat(Qt::PlainText); layout->addWidget(m_wallet);
    auto* balances=new QGroupBox(T("Protected balances"),this);
    auto* form=new QFormLayout(balances);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setLabelAlignment(Qt::AlignLeft);
    const std::array<const char*,6> names={"Available protected holdings","Reserved","Immature (spend maturity)","Pending incoming","Total protected holdings","Eligible protected stake"};
    for (size_t i=0;i<m_amounts.size();++i) {
        m_amounts[i]=new QLabel(this); m_amounts[i]->setTextFormat(Qt::PlainText);
        m_amounts[i]->setObjectName(QStringLiteral("shieldAmount%1").arg(static_cast<int>(i)));
        m_amounts[i]->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        m_amounts[i]->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        m_amounts[i]->setTextInteractionFlags(Qt::TextSelectableByMouse);
        if(i==4) { auto font=m_amounts[i]->font(); font.setBold(true); font.setPointSize(font.pointSize()+2); m_amounts[i]->setFont(font); }
        form->addRow(T(names[i]),m_amounts[i]);
    }
    m_held_label=new QLabel(T("Other held protected holdings"),balances);
    m_held_amount=new QLabel(balances);
    m_held_amount->setTextFormat(Qt::PlainText);
    m_held_amount->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    m_held_amount->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_held_amount->setObjectName("shieldHeldAmount");
    form->addRow(m_held_label,m_held_amount);
    m_held_label->hide(); m_held_amount->hide();
    layout->addWidget(balances);
    auto* note=new QLabel(T("Available holdings may still need to mature before they can be staked. Staking eligibility is not an additional balance."),this);
    note->setWordWrap(true); layout->addWidget(note);
    m_detail=new QLabel(this); m_detail->setTextFormat(Qt::PlainText); m_detail->setWordWrap(true); layout->addWidget(m_detail);
    m_refresh=new QPushButton(T("Refresh Quantum Shield status"),this);
    QObject::connect(m_refresh,&QPushButton::clicked,this,[this]{ invalidate(); tick(); });
    layout->addWidget(m_refresh);
    auto* controls=new QHBoxLayout;
    m_unlock=new QPushButton(T("Unlock wallet"),this);
    m_lock=new QPushButton(T("Lock wallet"),this);
    m_unlock->setObjectName("shieldUnlockWallet"); m_lock->setObjectName("shieldLockWallet");
    QObject::connect(m_unlock,&QPushButton::clicked,this,[this]{ if(m_unlock_action) m_unlock_action(); invalidate(); tick(); });
    QObject::connect(m_lock,&QPushButton::clicked,this,[this]{ if(m_lock_action) m_lock_action(); invalidate(); tick(); });
    controls->addWidget(m_unlock); controls->addWidget(m_lock); layout->addLayout(controls);
    auto* help=new QPushButton(T("Quantum Shield Help"),this);
    QObject::connect(help,&QPushButton::clicked,this,[this]{showShieldGuide(this);});
    layout->addWidget(help); layout->addStretch();
    auto* timer=new QTimer(this); QObject::connect(timer,&QTimer::timeout,this,[this]{tick();}); timer->start(250);
    invalidate();
}
void ShieldPage::setLockControls(std::function<void()> unlock,std::function<void()> lock) {
    m_unlock_action=std::move(unlock); m_lock_action=std::move(lock);
}
ShieldPage::~ShieldPage() { if(m_pending.valid()) m_pending.wait(); }
void ShieldPage::invalidate() {
    m_current.reset(); m_requested.reset(); m_age.invalidate();
    m_status->setText(T("Protection status unavailable."));
    m_detail->clear(); m_wallet->clear();
    m_unlock->setEnabled(false); m_lock->setEnabled(false);
    for(auto* label:m_amounts) label->setText(T("Unavailable"));
    m_held_amount->clear(); m_held_label->hide(); m_held_amount->hide();
}
void ShieldPage::tick() {
    using namespace std::chrono_literals;
    const auto scope=m_scope();
    if (!m_current || *m_current!=scope) {
        invalidate(); m_current=scope;
        m_wallet->setText(scope.loaded?T("Wallet: %1").arg(scope.display_name.isEmpty()?scope.wallet:scope.display_name):T("No wallet loaded"));
    }
    if (m_pending.valid() && m_pending.wait_for(0s)==std::future_status::ready) {
        try {
            const auto snapshot=m_pending.get();
            if(m_requested && *m_requested==scope) {
                m_status->setText(snapshot.status.isEmpty()?T("Protection status unavailable."):snapshot.status);
                m_detail->setText(snapshot.detail);
                m_held_label->setVisible(snapshot.held_amount.has_value());
                m_held_amount->setVisible(snapshot.held_amount.has_value());
                m_held_amount->setText(scope.masked?T("Hidden"):
                    snapshot.held_amount && !snapshot.held_amount->isEmpty()?*snapshot.held_amount:T("Unavailable"));
                for(size_t i=0;i<m_amounts.size();++i) m_amounts[i]->setText(scope.masked?T("Hidden"):snapshot.amounts[i].isEmpty()?T("Unavailable"):snapshot.amounts[i]);
            }
        } catch (...) { invalidate(); }
        m_requested.reset();
    }
    m_unlock->setEnabled(scope.loaded && scope.has_record && scope.locked && bool(m_unlock_action));
    m_lock->setEnabled(scope.loaded && scope.has_record && !scope.locked && bool(m_lock_action));
    if(scope.loaded && scope.has_record && scope.locked) {
        m_detail->setText(T("Wallet locked. Unlock to verify protected holdings. Lock again when finished."));
        for(auto* label:m_amounts) label->setText(T("Locked"));
        m_held_amount->setText(T("Locked"));
    }
    if(scope.masked) {
        for(auto* label:m_amounts) label->setText(T("Hidden"));
        m_held_amount->setText(T("Hidden"));
    }
    m_refresh->setEnabled(!m_pending.valid());
    if(!isVisible() || m_pending.valid() || (m_age.isValid() && m_age.elapsed()<10000)) return;
    m_age.start(); m_requested=scope;
    try { m_pending=std::async(std::launch::async,m_query,scope); }
    catch (...) { invalidate(); }
}
}
