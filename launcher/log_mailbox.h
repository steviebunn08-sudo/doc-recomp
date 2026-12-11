// Where the logs go that players choose to send (stop 80, docs/plans/log-collector.md): the address of the mailbox in
// mailbox/, "https://<name>.<account>.workers.dev", without a slash at the end. It is public, not a secret.
// Empty: the launcher never asks, the choice is not shown anywhere and nothing is sent.
#pragma once

inline constexpr wchar_t kLogMailbox[] = L"https://doc-logs.armored-wheels-ps2.workers.dev";
