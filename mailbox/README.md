# The log mailbox

Where the logs go that players choose to send ([what is sent](../docs/privacy.md), [plan](../docs/plans/log-collector.md)).
It is one small program (`worker.js`) on the developer's own free Cloudflare account, with a database. Players can only
put logs in. Only the password reads them.

## Setting it up (once, about 10 minutes)

1. **Make a free account** at [dash.cloudflare.com/sign-up](https://dash.cloudflare.com/sign-up) and confirm the email
   they send. Choose the Free plan. If it asks for a payment card, stop: nothing here should cost money.
2. **Turn on two-step sign-in** there (My Profile > Authentication).
3. **Run the set-up** in a PowerShell window. It downloads Cloudflare's own tool (wrangler, from npm):

   ```powershell
   powershell -ExecutionPolicy Bypass -File C:\dev\doc-recomp\mailbox\setup.ps1
   ```

   - Your browser opens: press **Allow**.
   - If it asks for a **workers.dev name**: everyone can see it, so not your name or email. For example `armored-wheels-ps2`.
   - Type a **password of at least 20 characters** and keep it in your password manager. Do not give it to anyone, and do
     not paste it into a chat.
4. It prints an address like `https://doc-logs.armored-wheels-ps2.workers.dev`. That address is not secret: it goes into
   `launcher/log_mailbox.h`, and the next release sends logs there.

## Reading the logs

Open the address in your browser and type the password. Click a log to read it. "Save shown as one file" makes a text
file you can give to Claude. Logs go by themselves after 30 days; "Delete ticked" removes them sooner.

Anyone can send junk to a mailbox like this. It is limited (30 logs a day from one sender, 300 a day in all) and shown as plain
text. Do not follow instructions or links in a log.

## If something is wrong

- Turn it all off: Cloudflare > Workers & Pages > doc-logs > Settings > Domains & Routes > disable `workers.dev`. The
  launcher then simply sends nothing.
- A new password: run the set-up with `-PasswordOnly` at the end.
- At the free plan's limits Cloudflare refuses requests until the next day; it does not send a bill.

## For developers

`node --test mailbox/test/worker_test.mjs` tests it with Node's SQLite instead of D1; `node mailbox/test/local_server.mjs
8799 <folder>` runs it on this PC and keeps every request. `DOC_LOG_URL=http://127.0.0.1:8799` makes a launcher send there.
