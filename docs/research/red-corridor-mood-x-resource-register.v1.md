# Red Corridor MooD-X resource register

Version: `v1`  
Recorded: 2026-08-15  
Scope: external resources pinned during the product, novelty, licensing, and funding assessment.

This is a navigation and provenance register, not a permission grant. Linked
projects, game media, samples, code, names, and documentation retain their
respective owners and licences. Do not copy implementation code, media, logos,
presets, or screenshots into MooD-X without a separate clearance decision.

## PSX/SPU technical references

| Resource | URL | Role | MooD-X boundary |
|---|---|---|---|
| PSX-SPX SPU documentation | <https://psx-spx.consoledev.net/soundprocessingunitspu/> | Public register, voice, noise, and reverb behaviour reference | Engineering/specification reference; not an implementation or asset licence |
| PSX-SPX documentation index | <https://psx-spx.consoledev.net/> | Independent PlayStation hardware reference | Use for clean-room behaviour reconstruction and validation |
| PsyDoom | <https://github.com/BodbDearg/PsyDoom> | Reconstructed runtime and comparison oracle | GPL-3.0; reference only until any reuse is explicitly cleared |
| psxdmh | <https://github.com/ben-michell/psxdmh> | WMD/LCD parser, renderer, and extraction-tool reference | GPL-3.0; keep as an external tool or complete a GPL-compatible distribution review |

## Prior-art and competitor references

| Resource | URL | Role | MooD-X boundary |
|---|---|---|---|
| PlayStation1Vsts | <https://github.com/BodbDearg/PlayStation1Vsts/releases> | Existing VAG sampler and PSX reverb VST prior art | Do not copy code; perform a file-level licence review before relying on it beyond comparison |
| GameVerb | <https://impactsoundworks.com/product/gameverb/> | Commercial SNES/N64/PSX reverb competitor | Market/prior-art reference only |
| Sound Processing Station | <https://soundfontguy.itch.io/sps> | PS1 SPU reverb/interpolation competitor | Market/prior-art reference only |

## Licensing and release references

| Resource | URL | Role | MooD-X boundary |
|---|---|---|---|
| JUCE 8 End User Licence Agreement | <https://juce.com/legal/juce-8-licence/> | Framework distribution and commercial-licensing terms | Confirm the applicable JUCE licence before shipping binaries |
| U.S. Copyright Office: copyright ownership | <https://www.copyright.gov/title17/92chap2.html> | Distinguishes ownership of a disc/copy from ownership of the work | General legal context; not jurisdiction-specific advice |
| U.S. Copyright Office: digital files FAQ | <https://www.copyright.gov/help/faq/faq-digital.html> | Backup, licence, and software-copy guidance | Do not treat disc ownership as blanket permission to redistribute extracted media |
| U.S. Copyright Office: DMCA overview | <https://www.copyright.gov/dmca/> | Access-control and circumvention context | Importer must not ship or promote circumvention of access controls |
| USPTO likelihood-of-confusion guidance | <https://www.uspto.gov/trademarks/search/likelihood-confusion> | Product-name and endorsement-risk context | Clear MooD-X branding; use game names only as necessary factual references |

## Funding reference

| Resource | URL | Role | MooD-X boundary |
|---|---|---|---|
| GitHub Sponsors overview | <https://docs.github.com/en/sponsors/getting-started-with-github-sponsors/about-github-sponsors> | One-time/monthly sponsorship mechanics and fee information | Funding does not grant Doom media, feature promises, or support obligations |
| GitHub Sponsors additional terms | <https://docs.github.com/en/site-policy/github-terms/github-sponsors-additional-terms> | Sponsor eligibility, lawful-use, and maintainer obligations | Describe donations truthfully; keep the project scope and support promise explicit |

## Project decisions captured from these resources

- A standalone reverb release can avoid Doom media, but PSX reverb itself is
  established prior art; differentiation must come from transparency,
  measured behaviour, and research provenance.
- Public code needs an explicit MooD-X licence and a completed third-party
  dependency audit. This register does not replace either one.
- A donation link is compatible with an archived research release, provided it
  does not promise maintenance or provide copyrighted game assets in return.
Let's- Any future product should ship only original, public-domain, or explicitly
  licensed samples and demonstrations.

## Verification note

URLs were recorded from the project assessment on 2026-08-15. Re-check terms,
pricing, availability, and licence text before a public release; this register
is intentionally not a snapshot of those sites' legal text.
