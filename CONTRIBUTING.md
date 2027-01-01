# Contributing to Lighthouse

We are all humans volunteering our free time to make this port as good as it can be. These guidelines keep the project maintainable and keep contributions reviewable. If you have questions or concerns about any of it, let us know.

## Original game code

Lighthouse sits on top of the Banjo-Kazooie [decomp project](https://gitlab.com/banjo.decomp/banjo-kazooie), and we want the original game code left as untouched as possible. Every edit there makes it harder to pull in upstream decomp changes, and harder to tell vanilla behavior apart from ours.

- **Put your code in `src/port`.** Enhancements, fixes and new features live there and attach to the game through GameInteractor hooks.
- **At most, add a VB hook.** If the behavior you need to change is buried in original code, wrap the vanilla condition in `GameInteractor_Should(VB_..., <vanilla condition>, ...)` and register the override from `src/port` with `COND_VB_SHOULD`. That should be the only change to the original file, and with no override registered the game behaves exactly as it did before. The codebase has tons of examples to follow, look around!

## Pull requests

- **Write the description yourself.** Descriptions written by AI may be met with AI responses. If you need AI to explain details, put such content inside a `<details>` block with a note disclosing such.
- **Keep it small.** One change per PR, limited in scope. Anything over a thousand changed lines will very likely be closed immediately.
- **Test it thoroughly.** This should be common sense, but you'd be surprised. We understand you may not be able to test Mac/Linux but they should at least be building successfully, if you run into issues here, just ask for help in the #development channel on Discord.
- **Match the codebase.** Follow the patterns already established in the code you are touching. Consistency is key.
- **Don't over-abstract.** If a block of code isn't used in three or more places, it probably doesn't need to be its own function. Focus on readability and maintainability over minimizing lines of code or being clever.
- **Comment sparingly.** A comment briefly explains why the code does something, or notes a side effect. Variable and function names should make the "what" clear on their own.
- **Stand behind it.** You are responsible for what you submit. Don't open a PR if you have no intention of fixing its bugs, iterating on feedback, or answering questions about it.

## AI

We are not anti-AI. We are anti-slop.

"AI" can mean everything from tab completion finishing a variable name for you, to asking a chatbot for advice, to prompting an entire feature into existence without reading a line of it. We can't realistically stop anyone from using it and we don't want to guess where on that range a PR sits, so here is what we expect:

- **Code only.** Absolutely no generative AI in non-code contributions. That includes textures, models, and audio such as music or sounds.
- **No fully AI-generated PRs.** We expect human contributions. That means human ideas, human direction, and human process. Bots acting autonomously will not be accepted.
- **Understand what you submit.** You should be able to explain every change and maintain it afterwards. Submitting code you don't understand shifts the work onto reviewers without adding value. Using AI to build your understanding is encouraged.

### Slop

Slop is low-quality code that reduces the maintainability of the project. It will be scrutinized. Signs of it:

- Overly verbose or overly complex code
- Brittle or bug-prone code
- Superfluous changes
- Comments that explain what the code does line by line
- Comments or markdown in clearly AI-generated prose ("not x, not y, not z", piles of em-dashes)

### Launchers

Lighthouse is a **non-profit** standalone release and does not require a third-party launcher to run. Releases are found in the [Releases](https://github.com/JiggyIndustries/Lighthouse/releases) section. Third-party launchers will not be supported and we do not advise using them. Do not submit issues or pull requests referencing a third-party launcher. If you are paying a subscription for a third-party launcher to use Lighthouse, then you are being swindled.