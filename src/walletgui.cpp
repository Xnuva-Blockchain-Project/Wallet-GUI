// SPDX-License-Identifier: MIT
#include "walletgui.h"
#include <QCheckBox>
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
void showShieldGuide(QWidget* parent) {
    QDialog dialog(parent); dialog.setWindowTitle(T("Quantum Shield Guide"));
    auto* layout=new QVBoxLayout(&dialog);
    auto* guide=new QTextBrowser(&dialog); guide->setOpenExternalLinks(false);
    guide->setPlainText(T("QUANTUM SHIELD\n\nWhat is it?\nAn additional cryptographic protection system intended to improve resilience against future quantum computers. It is not a guarantee of absolute security.\n\nAre my coins protected?\nOrdinary holdings are not automatically protected. A provider being available does not mean production protection is active. Check the network status before relying on protection.\n\nWhat do the balances mean?\nAvailable: verified unreserved holdings. Reserved: holdings set aside or subject to a pending spend. Immature: outputs subject to spend-maturity rules. Pending: unconfirmed incoming holdings. Total includes these four categories. Eligible stake is a separate measure and is not added to total. A stake may need to mature again before it can be used for staking.\n\nHow do I use it?\nProtected receiving, spending and conversion must be explicitly supported by the active network and wallet. Qualification mode is for testing only. Do not send real funds using experimental controls.\n\nBackups and recovery\nKeep your wallet backup and passphrase safe. Protected holdings require the relevant protected key records; ordinary address backups alone may not suffice. Verify recovery before relying on a backup.\n\nWhy is my balance unavailable?\nThe wallet may be locked, busy, missing a protected record, or not fully reconciled. Unavailable does not mean zero. Unlock through the normal wallet controls only if you choose to, then refresh."));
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
    auto* form=new QFormLayout;
    const std::array<const char*,6> names={"Available protected holdings","Reserved","Immature (spend maturity)","Pending incoming","Total protected holdings","Eligible protected stake"};
    for (size_t i=0;i<m_amounts.size();++i) {
        m_amounts[i]=new QLabel(this); m_amounts[i]->setTextFormat(Qt::PlainText);
        m_amounts[i]->setObjectName(QStringLiteral("shieldAmount%1").arg(static_cast<int>(i)));
        form->addRow(T(names[i]),m_amounts[i]);
    }
    layout->addLayout(form);
    m_detail=new QLabel(this); m_detail->setTextFormat(Qt::PlainText); m_detail->setWordWrap(true); layout->addWidget(m_detail);
    m_refresh=new QPushButton(T("Refresh Quantum Shield status"),this);
    QObject::connect(m_refresh,&QPushButton::clicked,this,[this]{ invalidate(); tick(); });
    layout->addWidget(m_refresh);
    auto* help=new QPushButton(T("Quantum Shield Help"),this);
    QObject::connect(help,&QPushButton::clicked,this,[this]{showShieldGuide(this);});
    layout->addWidget(help); layout->addStretch();
    auto* timer=new QTimer(this); QObject::connect(timer,&QTimer::timeout,this,[this]{tick();}); timer->start(250);
    invalidate();
}
ShieldPage::~ShieldPage() { if(m_pending.valid()) m_pending.wait(); }
void ShieldPage::invalidate() {
    m_current.reset(); m_requested.reset(); m_age.invalidate();
    m_status->setText(T("Protection status unavailable."));
    m_detail->clear(); m_wallet->clear();
    for(auto* label:m_amounts) label->setText(T("Unavailable"));
}
void ShieldPage::tick() {
    using namespace std::chrono_literals;
    const auto scope=m_scope();
    if (!m_current || *m_current!=scope) {
        invalidate(); m_current=scope;
        m_wallet->setText(scope.loaded?T("Wallet: %1").arg(scope.wallet):T("No wallet loaded"));
    }
    if (m_pending.valid() && m_pending.wait_for(0s)==std::future_status::ready) {
        try {
            const auto snapshot=m_pending.get();
            if(m_requested && *m_requested==scope) {
                m_status->setText(snapshot.status.isEmpty()?T("Protection status unavailable."):snapshot.status);
                m_detail->setText(snapshot.detail);
                for(size_t i=0;i<m_amounts.size();++i) m_amounts[i]->setText(scope.masked?T("Hidden"):snapshot.amounts[i].isEmpty()?T("Unavailable"):snapshot.amounts[i]);
            }
        } catch (...) { invalidate(); }
        m_requested.reset();
    }
    if(scope.masked) for(auto* label:m_amounts) label->setText(T("Hidden"));
    m_refresh->setEnabled(!m_pending.valid());
    if(!isVisible() || m_pending.valid() || (m_age.isValid() && m_age.elapsed()<10000)) return;
    m_age.start(); m_requested=scope;
    try { m_pending=std::async(std::launch::async,m_query,scope); }
    catch (...) { invalidate(); }
}
}
