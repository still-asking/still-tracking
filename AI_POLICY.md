<!--
SPDX-FileCopyrightText: 2026 Still Asking SAS
SPDX-FileContributor: Nicolas Désilles

SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception
-->

# AI Usage and Contribution Policy

**Status**: ACTIVE  
**Effective Date**: 2026-12-25  
**Last Updated**: 2026-12-25

---

## Introduction

Thank you for reading this.

As I'm setting up the foundations of the first public version of StillTracking, it is important for me to be transparent with my thought process when it comes to AI usage in software development.
It is also the opportunity to establish, for myself first and for future potential contributors to this project, a clear policy on this topic.

I'd like to open this with a personal note.

I'm not a developer. Or at least, I don't consider myself to be a respectable one (maybe one day ;-) ). Yes I write and read code, I put it together and I build things that work with code in the real world.
Although I have spent some decent time writing code since being a kid, I was always a bit too impatient or too much of a perfectionist to actually go through the entire process of properly building and maintaining a large codebase by myself.
I started with the Basic language, then moved on to Python which I became rather proficient in, then played with full-stack web development, C#, C++ and other joyful things.
But all combined, I've never invested the time to really become very proficient at any of these tools.

I am an engineer (although, not a software engineer...) and I have the theoretical background when it comes to algorithms, systems design, and computer science.
I cannot however have the pretension to say that I fully understand every piece of software tooling that I use (and I mean, how could I ?)
There is a magical thing about the complexity of the systems we use every day without even thinking about it.

All I ever wanted was to maybe one day, contribute to a little piece of technology somewhere and share it with people.
When the first LLM-assisted software development tools came around, I was very sceptical at first.
I tried a few things, and first, my own aversion and scepticism prevented me from letting any LLM from directly touching anything.

But slowly, my internal boundaries started to erode.

Within a few years, I started building large projects in the real world all by myself, relying more and more on delegating huge chunks of software development to AI.
By myself, I could do so much, it was addictive. The reward of the results was absolutely incredible for a while.

But at some point, things started to shift in my relationship with these tools.
I found myself pushing in the world very complex projects with 20,000+ lines of code within 10 days, not having written a single line.
I was feeling empty, like my soul had been sucked by this thing. I found myself frustrated with this thing, that is NOT intelligent, using weird words and writing terribly verbose code that lacked a lot of meaning and intent.
I had created a lot of things that worked, but I had very little idea how they worked.

And I hated that. I still do. I had not struggled with stupid bugs along the way. I had not appreciated the full thought process of creating that piece of software.
Sure I had created something that worked, and had some of my input in it, but inside, it was chaotic and disgusting.

Then, came the whole reflection about how AI is being pushed upon all of us right now by these VC-fueled companies that contradict almost everything I stand for in tech.
The ethical concerns, what I consider the many copyright violations in training models, the absurd environmental and social impact in this race to train models, the predatory financing models that are doomed to fail, it is just not right.
I hate so many things about how AI is used and deployed in this world.
And at the same time, I am fascinated by the science behind it, by the real help it gave me over the years, by what I was able to accomplish with it.

And frankly, I think I have stuck myself in a position where I cannot help myself not to use it. The productivity pressure of having to do too much in too little time because I promised I would do it and that I know it is possible.
How I sleep at night, is that I tell myself that I find AI tools useful to help me think about all the little details that I wish I could be able to think about myself, and that satisfies my perfectionism, that this way, I'm able to do things in the "proper way" much more.

Anyways. I'm full of contradictions and this is one of them.
I don't think I'm the only one in this situation.
I will use Claude to help write decent parts of this project and I wanted to be clear about how I would allow myself to do it, and to set a standard for how future people might want to join.
And of course, that could change in the future.

That's the end of my personal little rant.

## How I use AI on this project

**Note** Where the Core Principles contradict with the guidelines I set for myself, only the Core Principles apply to contributors.

_As of December 2026_, I will use two tools:

- Claude (Chat app)
- Claude Code

### Boundary

**I make the decisions, and I write the code where the behaviour of the software is decided.
AI can only write what follows from a decision I have already made.**

### What I do myself

- Architecture and design decisions, with the associated documentation
- The core logic: the parts that define what StillTracking is, what it does and how
- The interfaces and the data structures between components
- Bug fixes. AI can help me diagnose but I write the fix.
- Deciding what is tested and what the expected results are (in the context of writing automated tests)
- Final review of every change. No AI approves anything automatically.
- When time is short, I can ask Claude to write a small piece of core logic or an interface from a design I have decided. I review every line, and the commit carries Generated-by

### What I can delegate to AI

- Research (algorithms, technologies, syntax, best practices, etc)
- Planning work into phases and chunks, which I then validate
- Boilerplate and scaffolding for a structure I have defined
- Repetitive code and utility functions
- Refactoring that does not change behaviour
- Test generation but based on my logic input
- A second opinion in code review. I implement the changes myself if I deem it necessary
- First drafts of documentation, which I edit

### The rules I try to hold myself to (hey no one's perfect)

1. **Design first:** I write the interface and the intent before any code is generated.
2. **I read every line:** Nothing is merged that I cannot explain without the help of an AI tool.
3. **Small changes:** AI-written changes stay small enough to review in one sitting. This is very important.
4. **Rewrite and don't re-prompt:** If I don't understand or don't like the result, I write it myself.
5. **Everything labelled:** My commits carry `Assisted-by:` when AI helped me write, and `Generated-by:` when AI wrote and I reviewed.
6. **Exceptions are visible:** If I ship generated code I have not fully absorbed, I open an issue saying so, and I come back to it later.

The hand-written areas of the codebase are listed in [AGENTS.md](AGENTS.md#hand-written-areas), and the instructions given to AI agents (`AGENTS.md`) tell them not to modify those areas unless I ask.

_And first disclosure: I asked Claude to draft sections of this document and to make sure this document is coherent, as well as to correct the typos (so ironic I know...)_

## Purpose

This policy establishes clear expectations for the use of AI-assisted tools (such as ChatGPT, Claude, GitHub Copilot, or similar) when contributing to this project.

## Core Principles

### 1. Mandatory Disclosure

All contributors (myself first) must disclose when AI tools were used to assist in creating or modifying code, documentation, or other project contributions.

**How to disclose**:

- Mandatory commit trailer: `Assisted-by: [tool name]` when AI was used to help the contributor write code, and `Generated-by: [tool name]` when fully written by AI and reviewed by the contributor. That also applies to PR descriptions that must state the tool used and the extent.
- When asked by reviewers, answer honestly about AI use

### 2. Bounded Use

AI assistance is permitted with the following boundaries:

**Allowed**:

- Code assistance (with disclosure)
- AI code review of human-written or AI-generated code
- Documentation generation (with human review)
- Test generation (with human verification)
- Refactoring assistance

**Prohibited**:

- Autonomous agents submitting PRs without human involvement
- AI-generated media (images, art, video, audio). Text and code are the only AI-generated content accepted, under the other rules of this policy.
- AI-generated code the contributor doesn't understand
- Bulk AI-generated contributions without prior discussion

### 3. Human Understanding Required

Contributors **must fully understand everything they submit**. If you cannot explain what your changes do, and how they interact with the rest of the system, without the help of an AI tool, do not submit them.

Contributors must be able to:

- **Explain** their code in detail during review
- **Defend** design decisions and trade-offs
- **Debug** issues that arise from their contributions
- **Modify** the code based on review feedback

### 4. Human Accountability

The human contributor is fully accountable for:

- All bugs, security issues, and quality problems in their contributions
- Code correctness, performance, and maintainability
- Ensuring contributions meet project standards
- Fixing issues found in review or production

The AI tool is not accountable. The contributor who submits the code is.

### 5. Human-Edited Communication

Issues, pull request descriptions, review comments and discussions may be written with AI assistance, but a human must review and edit them before posting.
AI output tends to be long and noisy. Do the research yourself and cut it down to what matters.

### 6. No sensitive data in AI tools

Do not paste into an AI tool, as part of work on this project:

- Secrets: passwords, API keys, tokens
- Non-public information about a real installation: network plans, IP addresses, credentials, floor plans
- Recordings or tracking data of people

## Implementation

> **Note**: For now, I'm the only contributor. So the following are just guidelines for when more people get involved.

### For Contributors

Before submitting AI-assisted contributions:

1. **Understand the code fully** - Review every line, understand every decision
2. **Test thoroughly** - Verify the code works as intended
3. **Review for security** - Check for common vulnerabilities (injection, exposure of secrets, etc.)
4. **Disclose AI use** - Be transparent in your PR description
5. **Be prepared to explain** - Expect reviewers to ask questions

### For Reviewers

When reviewing AI-disclosed contributions:

1. **Ask clarifying questions** - Verify contributor understanding
2. **Focus on logic and design** - AI often gets syntax right but logic wrong
3. **Check for common AI pitfalls**:
   - Hallucinated functions/APIs
   - Over-complicated solutions
   - Security issues (deprecated functions, unsafe patterns, missing bounds checks - AI tools don't always flag these)
   - Missing error handling
4. **Treat as you would any contribution** - High standards apply regardless of how code was created

### Enforcement

None yet, as the situation has not happened yet.

## Rationale

**Why strict rules at all?**

The Ghostty project puts it better than I can:

> In a perfect world, AI would produce high-quality, accurate work every time. But today, that reality depends on the driver of the AI.
> And today, most drivers of AI are just not good enough. So, until either the people get better, the AI gets better, or both, we have to have strict rules to protect maintainers.
>
> [Ghostty AI Usage Policy](https://github.com/ghostty-org/ghostty/blob/44d45fd828674ec65077366c9aa725a7e4741c71/AI_POLICY.md)

**Why mandatory disclosure?**

- Helps reviewers know where to focus scrutiny
- Allows community to learn what works (and what doesn't)
- Builds trust through transparency
- Creates data for improving my practices

**Why human accountability?**

- Code quality depends on human understanding
- Contributors learn by being responsible for their code
- Maintains high standards regardless of tool use
- Prevents "AI did it" excuse culture

**Why bounded use?**

- Prevents spam and low-effort contributions
- Protects project character and community culture
- And just basic common sense tbh

## Review and Updates

This policy will be reviewed as needed and updated based on:

- Community feedback
- Observed effectiveness
- Evolution of AI tools
- Lessons learned
- My own fuckups

**Policy Version**: 1.0  
**Next Review**: when necessary

## Attribution

The structure of this policy and parts of its text are adapted from the `AI_POLICY.md` template in the [AI Contribution Policy Guide](https://gitlab.com/redhat/osaipo/ai-adoption/ai-policy-guide) by Red Hat's Open Source and AI Program Office (OSAIPO), released under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Template version: commit `c94e9011873cb7843a1afe6771e21c712a193e26`, retrieved on 2026-12-25.

Principles 3 and 5, and the rule on AI-generated media, are adapted from the [Ghostty AI Usage Policy](https://github.com/ghostty-org/ghostty/blob/44d45fd828674ec65077366c9aa725a7e4741c71/AI_POLICY.md) (MIT licence), retrieved on 2026-12-25.

Both sources have been substantially modified. The personal note, the "How I use AI on this project" section and all opinions in this document are mine, and do not represent the views of Red Hat or the Ghostty project.
