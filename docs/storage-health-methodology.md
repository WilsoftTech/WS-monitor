# Storage Health Methodology

How the Storage page decides what to say about a disk. The rules are in `storage/health.blood`, and each has a test in `storage/health_tests.blood`.

**Coverage:** NVMe disks automatically. SATA disks, including those in USB enclosures, on request and with administrator permission; see `storage-elevated-helper-design.md`.

## Principles

1. The verdict uses limits from the drive or from the NVMe standard. None is invented here. The health percentage is separate; see below.
2. Every warning names the reading that caused it.
3. No reading means "Health not known". It is never shown as healthy or as a fault.
4. Indicators that the drive does not report are listed next to the verdict.
5. No failure dates.

## NVMe rules

| Reading | Verdict |
|---|---|
| Drive has switched to read-only | Serious warning |
| Drive reports degraded reliability | Serious warning |
| Spare capacity below the drive's limit, or its warning bit is set | Serious warning |
| Power-loss backup failed | Serious warning |
| Temperature at or above the drive's critical limit | Serious warning |
| Temperature at or above the drive's warning limit, or its warning bit is set | Needs attention |
| Any uncorrected data error, ever | Needs attention |
| Rated endurance used is 100% or more | Needs attention |
| A warning bit the Windows SDK header lists as reserved | Needs attention |
| None of the above | Healthy |

The worst finding decides the verdict. A serious warning also advises a backup.

## ATA S.M.A.R.T. rules

In `storage/smart.blood`, tested in `storage/smart_tests.blood`.

| Reading | Verdict |
|---|---|
| The drive's own result says a limit was exceeded | Serious warning |
| A failure attribute is at or below its limit | Serious warning |
| A wear or age attribute is at or below its limit | Needs attention |
| Any attribute was at or below its limit in the past | Needs attention |
| None of the above, and the drive gave a result or at least one usable limit | Healthy |

Raw numbers never change the verdict, because their meaning differs between makers. This includes reallocated and pending sectors, so a drive can show some of these and still be "Healthy". They do lower the percentage, and the page then says that problems were counted. Temperature is the lowest byte of attribute 194, a common convention.

## Health percentage

In `storage/condition.blood`, tested in `storage/condition_tests.blood`. It follows the default method that Hard Disk Sentinel [publishes](https://hdsentinel.com/help/en/52_cond.html). The weights are that vendor's choice, not a standard. The percentage is an estimate shown with the verdict, and never changes it.

**ATA.** Start at 100% and multiply by (100% − penalty) for each attribute below. The penalty is the count, taken from the lowest 16 bits of the raw number, times the weight, up to the maximum.

| Attribute | Weight | Maximum |
|---|---|---|
| 5 Reallocated sectors | 1% | 70% |
| 7 Seek errors | 0.5% | 20% |
| 10 Spin retries | 3% | 60% |
| 196 Reallocation events | 0.6% | 30% |
| 197 Pending sectors | 0.6% | 48% |
| 198 Offline uncorrectable sectors | 1% | 70% |

With no problems counted, a solid state drive shows its own wear value instead: the lowest of attributes 173, 177, 202, 231 and 233. **NVMe:** the lower of spare capacity and endurance left. Sentinel's [SSD page](https://www.hdsentinel.com/ssd_case_health_decrease_wearout.php) names both values. That it uses the lower one comes from a search summary of its forum, not from a page that was read.

The published method leaves some cases open. These are Wilsoft's choices, so the result can differ from Sentinel's:

- With both problems and wear, the lower figure counts.
- A seek error number above 65,535 is ignored, because some makers pack a seek total into it.
- Attribute 169 is not used for wear, because on some drives its value stays at 100 while only the raw number falls.
- Wear is read only when the drive identifies itself as solid state. The same numbers mean other things on mechanical disks.
- A wear value of 0 or above 100 is unclear. Without counted problems there is then no percentage.
- NVMe data errors do not lower the percentage. They change the verdict.
- Results are rounded down, so 100% means that nothing was deducted.

Disks without health data have no percentage.

## Shown, but not judged (NVMe)

| Reading | Reason |
|---|---|
| Error log entries, and the causes in the error log | Often harmless, such as a command the drive does not support. Data errors that matter are judged through the uncorrected error count |
| Unexpected power losses | Describes how the computer was switched off, not the drive |
| Hours, power cycles, data read and written | No limit exists to compare them with |
| Time spent at or above the temperature limits | Past events. The current temperature is judged instead |

## Readings that need care

- **Empty page.** Some virtual drives may answer with zeros, which would look perfect. A page with no temperature, spare, power cycles, hours or written data gives "Health not known".
- **Spare 0% with limit 0%**, or a value above 100%, counts as not reported.
- **Endurance** can pass 100% and stops counting at 255%.
- **Data read or written of zero** is shown as not reported.
- **Hours** may leave out time in low-power states.
- **Uncorrected errors** never return to zero, so that finding is permanent.

## NVMe error log

In `storage/nvme_errors.blood`. The drive keeps its latest errors, and the app reads as many entries as the drive says it holds, up to 64. They are grouped by cause, newest first.

- Entries have a lifetime number but no date, so none is shown.
- A sector is shown only for data errors. For others the field may be left unset.
- Codes without a known meaning are shown as numbers.
- Many drives clear the entries when they lose power but keep the lifetime count, so an empty log does not mean that there were no errors.

## When health is read

With every device check (startup, device changes, Refresh), and every 60 seconds while the Storage page is open. The repeated reading opens NVMe disks only, so it cannot wake a sleeping mechanical disk. It may briefly wake a second NVMe disk from a low-power state.

## Sleeping disks

While the Storage page is open, the app also asks Windows every 60 seconds whether each disk other than NVMe is powered. This opens the disk without access rights and sends it no query. If Windows has turned the disk off, the page says "Asleep when last checked".

- Only "off" is shown. A disk can spin down by its own timer, or inside an enclosure, without Windows knowing, so a powered disk is never described as awake.
- The answer is discarded after a device check or a S.M.A.R.T. reading, because either may wake the disk.
- NVMe disks are left out, because the answer was once wrong for one.

## Validation

- The percentage gives 98% and 95% for Sentinel's two published default-method results. It was not compared with the Sentinel program itself. On the NVMe SSD it shows 100% (spare 100%, endurance used 0%). It has not yet been seen live on a SATA disk, and lowered percentages were tested with invented data only.
- Live checks on one NVMe SSD: the temperature agrees with a separate Windows query within 3 °C, and lifetime counters do not go backwards between two readings.
- Windows also reports that SSD as healthy.
- Sleep was tested with one USB stick on battery. With the Storage page open, Windows turned the stick off after about two minutes, the page showed it as asleep, and the app neither accessed the stick nor woke it. No mechanical disk was available.
- The error log of that SSD is empty, which agrees with its lifetime count of zero. Entries with content were tested with invented data only.
- Warnings were tested with invented data only. No failing drive was available.
- NVMe values were compared with smartctl 7.5 in back-to-back readings. All 12 matched: warning bits, temperature, spare and its limit, endurance, data read and written, power cycles, hours, unsafe shutdowns, media errors and error log entries.
- SATA values from the desktop app were compared with smartctl 7.5 on a Verbatim Vi550 S3 in a USB enclosure. The overall result and the value, worst value and limit of all 16 attributes matched, apart from the temperature, which is a live reading (27 °C, then 29 °C). Twelve raw numbers were identical. The other four (12, 192, 194 and 234) changed as expected: the readings were minutes apart, and the disk was reconnected between them.
