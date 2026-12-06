# Safety, Ethics & Legal Ground Rules

Read this before running anything that transmits RF or connects to a real vehicle.
This repository is a teaching scaffold for an academic cyber-physical security project.

## Scope of authorized use

- Only against **equipment you own** or are **explicitly authorized in writing** to test.
- CAN work: on a **bench harness** or **your own vehicle**, never a vehicle in service on a
  public road and never someone else's car.
- Radio work: on a **shielded / low-power bench** with **your own key fob** and a dummy
  receiver. Never aimed at a real, parked, or third-party vehicle.

## RF jamming is regulated

The "jam" step of a RollJam-style attack means **transmitting** on a band to deny a legitimate
receiver. Intentional jamming is **illegal in most countries** (e.g. prohibited under FCC rules
in the US, and equivalent telecom regulations elsewhere), regardless of intent. This repo does
**not** implement a functional jammer. Do not add one for use outside a licensed, shielded lab
environment.

## What this repo intentionally does NOT provide

To keep this educational rather than a deployable theft tool, the following are left as documented
`TODO` placeholders, not working code:

- Precise jamming-tone tuning calibrated to defeat a specific receiver.
- Rolling-code counter manipulation / resynchronization tuned to a real manufacturer's scheme.
- Any vehicle-specific CAN payloads that perform a safety-relevant action.

Filling these in for anything other than your own authorized bench equipment may be a crime.

## Traces & detection

CAN injection leaves evidence: bus errors, Diagnostic Trouble Codes (DTCs), irregular traffic
timing, and physical signs. Part of the research value is understanding what a defender can observe.

## If in doubt

Stop and ask your project supervisor. "I was curious" is not a legal defense.
