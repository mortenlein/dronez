# Task: dronez-juce-spike

## Purpose

Explore JUCE as the future native low-latency engine for Dronez without derailing the current prototype.

This is a later task. Do not start until the Electron/Svelte/Tone.js prototype has proven the core workflow.

## Goal

Create a minimal JUCE standalone proof of concept that can:

- load one local sample
- play a sustained drone
- respond to MIDI note input if feasible
- expose a few parameters
- run with low latency on Windows

## Non-Goals

- no full port
- no plugin build yet
- no full UI
- no attempt to replace the prototype
- no complex preset system

## Done When

- JUCE project builds locally
- standalone app runs
- audio output works
- basic latency notes are documented
- recommendation is made: continue JUCE or defer
