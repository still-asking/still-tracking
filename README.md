<!--
SPDX-FileCopyrightText: 2026 Still Asking SAS
SPDX-FileContributor: Nicolas Désilles
SPDX-License-Identifier: AGPL-3.0-or-later WITH LicenseRef-StillTracking-vendor-sdk-exception
-->

<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/logo-dark.svg">
    <img alt="StillTracking" src="docs/assets/logo-light.svg" width="420">
  </picture>
</h1>

## What is it?

StillTracking is an **open-source**, real-time data processing software to **build interactive systems** in the real world.

It uses data from sensors on a network (2D LIDAR sensors, depth cameras, ...) to detect touch, objects and people on surfaces and in spaces, and provides a user-friendly way to use this information in creative media software (such as TouchDesigner, SMODE, ...) with standard protocols (OSC, TUIO, ...).

## Status

This repo hosts a re-development of this project based on a prototype tested on a real installation for a year.

This is in early development. There is nothing to install or test yet.

Anything and everything may change! (although I hope it doesn't change THAT much)

Once it is a little bit usable, a Getting Started section will be added.

## Why?

I have worked on many interactive installation projects over the past few years.
The use case for interactive media is more and more requested, but as of now, only a few tools and solutions exist to do this. Most are proprietary and quite expensive to operate, and the few open/free ones are either a pain to use or made for a very narrow use case.

It is hard for people to enter this space when the tools to create such installations are hard to access.

And I prefer when budgets go to good standard hardware (like quality sensors and computers) and to paying for people's time to actually do the fun work of integrating the tech on the projects.

Another reason is more personal: the existing tools don't fit very well how I like to design these systems (at least to the extent of my knowledge). I want to run a tracking system like an industrial piece of code on redundant hardware and standard networking infrastructure. I want it to be resilient in case something fails. I want its architecture to be modular and extensible. And I want it to be easy to use (to a reasonable extent).

StillTracking is primarily for Creative Technologists, Technical Integrators, and AV teams that work on permanent and temporary interactive installations.

## What StillTracking does for you

Here is what it will do:

- Async data from multiple sensor types is aggregated and processed in one place. You can then cover a zone with multiple sensors and mitigate things like occlusion.
- Output tracking data is sent at a fixed rate (50 Hz, 60 Hz, ...) and includes interpolation and smoothing.
- The output data is sent with standard protocols that almost every creative software understands already (OSC, TUIO, ...). For point clouds, the most standard transport protocol possible is used (unfortunately no common protocol seems to already exist to stream point clouds).
- All the heavy processing is done for you in StillTracking and you can customize it.
- You configure everything in a web app in a browser.

What StillTracking does NOT do:

- It does not process the tracking data in any creative way, like detecting gestures for example. This work should be done outside of StillTracking.
- It does not produce any visuals.
- It is not a safety system and should not be used as one.
- It does not identify people, for obvious privacy reasons.

## How it works

TODO

## A few specs

TODO

## Contributing

Please do not contribute for now :-)

## License

StillTracking is licensed under the [GNU AGPL-3.0 or later](LICENSE.md), with an [exception for sensor vendor SDKs](LICENSE_EXCEPTION.md).

### Why this license?

I want anyone to be able to install StillTracking, learn with it, use it and modify it, and I want this to never change. I don't mind people or companies making money with it, quite the opposite: PLEASE use it on your paid projects.

What I don't want is for someone to take this work and turn it into a closed product. The AGPL prevents that. I also hope that people who improve StillTracking will share their work here, so that it gets better for everyone.

If you distribute StillTracking, or let others use your modified version over a network, you must give them the source code under this same license. That's it.

What motivates me is building cool real-world projects, not selling a software product.

### Good to know

- Some sensor manufacturers only provide closed-source SDKs. The exception allows StillTracking to be distributed with them.
- Contributors keep the copyright on their contributions.
- The StillTracking logo is not covered by this license. It has [its own terms](LICENSES/LicenseRef-StillTracking-logo.txt).
