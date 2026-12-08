# XNUVA Wallet-GUI

Reusable Qt 6 wallet presentation module for Profundus-based currencies. First host: Uminta.

The module owns opt-in preferences, the Quantum Shield presentation and offline guide, and session formatting. Native hosts retain wallet ownership, consensus, signing, key custody, block production, RPC validation and shutdown. No network access, key access or automatic mining/staking is implemented in this module.

## Integration
Pin a Git submodule revision; include `cmake/XnuvaWalletGui.cmake` and call `xnuva_add_wallet_gui(host_target)`. The host provides read-only snapshot callbacks and wallet identity/visibility. The host must stop its producers when participation is revoked and destroy the page before node teardown. The module's async worker captures only a host-owned read-only callback and an immutable scope; it never accesses Qt widgets or wallet model pointers off the GUI thread.

Qualification status: initial source candidate; native build and runtime verification pending. No production protection claim. Existing host Qt forms and producer controls are not yet extracted.

The wallet selector row is independent of toolbar overflow. Friendly names are GUI-only aliases stored by host-provided identity, never database renames or proof of protection.

ShieldScope carries host-verified record presence and lock state. Unlock/lock buttons delegate to native host controls; the shared GUI never handles passphrases. Locked balances are not treated as zero.
