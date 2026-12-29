# Contributing to FreeSCP

Thank you for being here. Bug reports, ideas, documentation, testing on your machine and code are all welcome.

FreeSCP is maintained by one person in their spare time, so an answer may take a few days. If you hear nothing for
two weeks, please ask again.

## Report a bug

[Open an issue](https://github.com/oegea/FreeSCP/issues/new/choose). What helps most:

- FreeSCP's version, your system (macOS or Linux version, Apple Silicon / Intel / ARM),
- the protocol, what you did, what happened and what you expected,
- the end of the diagnostics log: **Options > Open Diagnostics Log File**. Host and user names appear in it: remove
  what you do not want to publish.

If a bug could expose passwords, keys or files, please do not describe it in public: open an issue that only says you
have found a security problem, and we will agree on a private way.

## Propose a feature

FreeSCP's goal is to replicate WinSCP on macOS and Linux. The easiest question is: **does WinSCP have it?**

- **Yes:** it fits. The [roadmap](docs/porting/ROADMAP.md) lists what is missing; tell us which one matters to you.
- **No:** open an issue anyway if you think it is worth it, but it will probably not go in. That is no judgement on
  the idea, it is how a small project stays finishable.

## Send code

1. **For anything larger than a small fix, open an issue first** and say you would like to do it. It avoids two people
   doing the same, or work that does not fit.
2. Fork, make a branch from `next`, and open the pull request against `next`. Several small ones are better than a
   large one.
3. [docs/development.md](docs/development.md) explains how to build and test; [AGENTS.md](AGENTS.md) has the rules of
   the repository on one page. The two that matter most: WinSCP's own files (`source/`, `libs/`...) stay as they are, and
   a fix comes with a check that fails without it, when that is possible.
4. CI builds and tests every pull request on macOS and Linux. You do not need both.

Do not worry about getting everything right: an incomplete pull request with a good explanation is a fine start, and we
can finish it together.

**AI tools** are fine; this project uses them too. Please understand and test what you send, and say so if you used one.

**You have a fork with something useful?** Tell us. We would rather bring it over together, with your name on it, than
write it twice.

By contributing you agree that your work is distributed under the [GPLv3](LICENSE), like the rest of the project.

## Other ways to help

Try the new version on a system or against a server we do not have, answer someone's issue, improve these pages, or
[support the project](https://ko-fi.com/oriolegea) and [WinSCP](https://winscp.net/eng/donate.php), whose engine it runs.

Please be kind to each other. That is the whole code of conduct.
