# The harness on AWS

`oblivion-harness.yaml` is a CloudFormation template: one GPU machine (EC2) for
each Claude session, deleted when the session ends. Checked with cfn-lint and
against a simulated AWS (moto) on 2026-12-25; **not yet run on real AWS**, and
no game has been installed on such a machine yet.

- **Bucket** (private, same region as the stack): the GOG installer with all its
  parts, MenuQue and further mods under `oblivion/games/`; each session's files
  under `oblivion/sessions/<session>/`.
- **Lambda** (output `LambdaName`), invoked with a JSON payload:
  - `{"action": "start", "session": "<name>"}` starts the session's machine from
    the newest image, or answers with the one it has; `"base": true` starts from
    plain Ubuntu instead.
  - `{"action": "stop", "session": "<name>"}` deletes it.
  - `{"action": "image", "session": "<name>"}` makes the image later machines
    start from. The machine restarts for it.
  - `{"action": "list"}` lists all machines.
- **Commands** go to the machine through SSM (`aws ssm send-command`, document
  `AWS-RunShellScript`). The machines accept no inbound connections.
- **Deletion:** by `stop`, after `IdleMinutes` without an SSM command, or after
  about `MaxHours` even while a command runs. Copy results to S3 before that.
- **Access:** the IAM user `ClaudeUserName` may invoke the Lambda, send commands
  to these machines, read `oblivion/` and write `oblivion/sessions/`. Its access
  key belongs in the Claude environment's variables, never in this repository.
  All sessions share it: they are kept apart by name only.
- **Quota:** each `xlarge` machine takes 4 vCPUs of "Running On-Demand G and VT
  instances"; `MaxMachines` (10) needs 40.
