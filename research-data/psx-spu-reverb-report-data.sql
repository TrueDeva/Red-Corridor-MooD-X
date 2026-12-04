-- Red Corridor MooD-X: PS1 SPU reverb report datasets
-- Generated 2026-07-15. Metadata only, with no game audio or sample payloads.
--
-- Upstream evidence:
--   Sony PsyQ Sound FAQ: preset work-area sizes
--   https://psx.arthus.net/sdk/Psy-Q/DOCS/FAQ/snd3.pdf
--
--   PsyDoom retail-compatible sound tables: map assignment and reuse counts
--   https://github.com/BodbDearg/PsyDoom/blob/master/game/Old/Doom/Base/Old_s_sound.cpp
--
-- Values are retained explicitly so the app report has a deterministic,
-- reviewable snapshot independent of copyrighted source assets.

-- Dataset: headline
SELECT
    1       AS global_processors,
    24      AS voice_count,
    22050   AS wet_rate_hz,
    44100   AS output_rate_hz,
    59      AS active_assignments,
    23      AS hall_assignments,
    98368   AS largest_work_bytes,
    0.1876  AS largest_work_share;

-- Dataset: memory_footprint
WITH t(
    preset,
    description,
    work_bytes,
    ram_share,
    doom_map_assignments,
    doom_used,
    rank_by_size
) AS (
    VALUES
        ('Studio A', 'Studio, small',                8000, 0.0153,  2, TRUE,  1),
        ('Room',     'Small room',                    9920, 0.0189,  0, FALSE, 2),
        ('Pipe',     'Pipe echo',                    15360, 0.0293,  0, FALSE, 3),
        ('Studio B', 'Studio, medium',               18496, 0.0353, 10, TRUE,  4),
        ('Studio C', 'Studio, large',                28640, 0.0546, 11, TRUE,  5),
        ('Hall',     'Hall',                         44512, 0.0849, 23, TRUE,  6),
        ('Space',    'Space echo / universal space', 63168, 0.1205, 13, TRUE,  7),
        ('Echo',     'Echo',                         98368, 0.1876,  0, FALSE, 8),
        ('Delay',    'Delay',                        98368, 0.1876,  0, FALSE, 9)
)
SELECT * FROM t;
-- Dataset: doom_usage
WITH t(mode, map_assignments, share_all, share_active, common_depths) AS (
    VALUES
        ('Hall',     23, 0.377, 0.390, '0x1FFF; 3 x 0x17FF'),
        ('Space',    13, 0.213, 0.220, '0x0FFF'),
        ('Studio C', 11, 0.180, 0.186, '0x2FFF; 2 x 0x26FF'),
        ('Studio B', 10, 0.164, 0.169, '0x27FF; 3 x 0x2DFF'),
        ('Studio A',  2, 0.033, 0.034, '0x23FF'),
        ('Off',       2, 0.033, NULL,  '0x0000')
)
SELECT * FROM t;
-- Dataset: reused_sequences
WITH t(sequence, bank, assignments, mode_count) AS (
    VALUES
        (90,  'MUSLEV1.LCD',  'Space 0x0FFF; Hall 0x1FFF; Studio C 0x2FFF', 3),
        (91,  'MUSLEV2.LCD',  'Space 0x0FFF; Hall 0x1FFF',                 2),
        (94,  'MUSLEV5.LCD',  'Studio A 0x23FF; Studio C 0x2FFF',         2),
        (102, 'MUSLEV13.LCD', 'Space 0x0FFF; Hall 0x1FFF',                 2),
        (108, 'MUSLEV19.LCD', 'Hall 0x1FFF; Studio C 0x2FFF',              2)
)
SELECT * FROM t;
