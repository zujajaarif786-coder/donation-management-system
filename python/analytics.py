"""
analytics.py
==============================================================================
Donation Management System - Data Analysis Module

This module is designed to be used in TWO ways:

  1. STANDALONE:  python analytics.py donations.json
     Reads a JSON dataset exported by the C++ layer and writes a text
     report + a matplotlib chart to the ./reports directory.

  2. EMBEDDED (CPython API via Python.h):
     The C++ AnalyticsEngine imports this module and calls
     `analyze_donations_json(json_string)` directly. The function returns
     a JSON string, which C++ parses (see AnalyticsEngine.cpp).

Keeping a single, pure-Python entry point (`analyze_donations_json`) that
takes and returns plain strings makes the C++/Python boundary trivial:
no custom object marshalling is needed on the C++ side.
==============================================================================
"""

from __future__ import annotations

import json
import os
import sys
import statistics
from dataclasses import dataclass, field
from datetime import datetime
from collections import defaultdict
from typing import Any

# matplotlib is optional at import time so that the module can still be
# embedded even if the plotting backend isn't installed; we degrade
# gracefully to a text-only report in that case.
try:
    import matplotlib
    matplotlib.use("Agg")  # headless backend - no GUI needed
    import matplotlib.pyplot as plt
    _HAS_MATPLOTLIB = True
except ImportError:
    _HAS_MATPLOTLIB = False

REPORTS_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "reports")


# ---------------------------------------------------------------------------
# Data model
# ---------------------------------------------------------------------------
@dataclass
class DonationRecord:
    donation_id: int
    donor_id: int
    donor_name: str
    donor_type: str
    amount: float
    donation_date: str          # ISO format "YYYY-MM-DD"
    category_name: str

    @staticmethod
    def from_dict(d: dict) -> "DonationRecord":
        return DonationRecord(
            donation_id=int(d["donation_id"]),
            donor_id=int(d["donor_id"]),
            donor_name=str(d.get("donor_name", "Unknown")),
            donor_type=str(d.get("donor_type", "Individual")),
            amount=float(d["amount"]),
            donation_date=str(d["donation_date"]),
            category_name=str(d.get("category_name", "General Fund")),
        )


@dataclass
class AnalysisResult:
    total_donations: float = 0.0
    average_donation: float = 0.0
    donation_count: int = 0
    top_donor_segments: list = field(default_factory=list)   # [(type, total)]
    top_donors: list = field(default_factory=list)           # [(name, total)]
    category_breakdown: dict = field(default_factory=dict)   # {category: total}
    monthly_trend: list = field(default_factory=list)        # [(month, total, growth_pct)]
    report_text_path: str = ""
    report_chart_path: str = ""

    def to_dict(self) -> dict:
        return {
            "total_donations": round(self.total_donations, 2),
            "average_donation": round(self.average_donation, 2),
            "donation_count": self.donation_count,
            "top_donor_segments": self.top_donor_segments,
            "top_donors": self.top_donors,
            "category_breakdown": {k: round(v, 2) for k, v in self.category_breakdown.items()},
            "monthly_trend": self.monthly_trend,
            "report_text_path": self.report_text_path,
            "report_chart_path": self.report_chart_path,
        }


# ---------------------------------------------------------------------------
# Core analysis logic
# ---------------------------------------------------------------------------
def _compute_monthly_trend(records: list[DonationRecord]) -> list[tuple[str, float, float]]:
    """Aggregate donations by calendar month and compute month-over-month growth %."""
    monthly_totals: dict[str, float] = defaultdict(float)
    for r in records:
        try:
            month_key = datetime.strptime(r.donation_date, "%Y-%m-%d").strftime("%Y-%m")
        except ValueError:
            month_key = r.donation_date[:7]  # best-effort fallback
        monthly_totals[month_key] += r.amount

    ordered_months = sorted(monthly_totals.keys())
    trend: list[tuple[str, float, float]] = []
    previous_total: float | None = None

    for month in ordered_months:
        total = monthly_totals[month]
        if previous_total is None or previous_total == 0:
            growth_pct = 0.0
        else:
            growth_pct = ((total - previous_total) / previous_total) * 100.0
        trend.append((month, total, round(growth_pct, 2)))
        previous_total = total

    return trend


def _compute_segments(records: list[DonationRecord]) -> list[tuple[str, float]]:
    totals: dict[str, float] = defaultdict(float)
    for r in records:
        totals[r.donor_type] += r.amount
    return sorted(totals.items(), key=lambda kv: kv[1], reverse=True)


def _compute_top_donors(records: list[DonationRecord], limit: int = 5) -> list[tuple[str, float]]:
    totals: dict[str, float] = defaultdict(float)
    for r in records:
        totals[r.donor_name] += r.amount
    return sorted(totals.items(), key=lambda kv: kv[1], reverse=True)[:limit]


def _compute_category_breakdown(records: list[DonationRecord]) -> dict[str, float]:
    totals: dict[str, float] = defaultdict(float)
    for r in records:
        totals[r.category_name] += r.amount
    return dict(sorted(totals.items(), key=lambda kv: kv[1], reverse=True))


def analyze_donations(records: list[DonationRecord]) -> AnalysisResult:
    """Pure computation - no I/O. Kept separate so it's unit-testable."""
    result = AnalysisResult()

    if not records:
        return result

    amounts = [r.amount for r in records]
    result.total_donations = sum(amounts)
    result.donation_count = len(amounts)
    result.average_donation = statistics.mean(amounts)
    result.top_donor_segments = _compute_segments(records)
    result.top_donors = _compute_top_donors(records)
    result.category_breakdown = _compute_category_breakdown(records)
    result.monthly_trend = _compute_monthly_trend(records)

    return result


# ---------------------------------------------------------------------------
# Report generation (I/O boundary)
# ---------------------------------------------------------------------------
def _ensure_reports_dir() -> str:
    os.makedirs(REPORTS_DIR, exist_ok=True)
    return REPORTS_DIR


def _write_text_report(result: AnalysisResult) -> str:
    reports_dir = _ensure_reports_dir()
    path = os.path.join(reports_dir, "donation_report.txt")

    lines = []
    lines.append("=" * 60)
    lines.append("DONATION MANAGEMENT SYSTEM - ANALYTICS REPORT")
    lines.append(f"Generated: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}")
    lines.append("=" * 60)
    lines.append("")
    lines.append(f"Total Donations   : {result.total_donations:,.2f}")
    lines.append(f"Donation Count    : {result.donation_count}")
    lines.append(f"Average Donation  : {result.average_donation:,.2f}")
    lines.append("")
    lines.append("-- Donor Segment Breakdown --")
    for segment, total in result.top_donor_segments:
        lines.append(f"  {segment:<15}: {total:>15,.2f}")
    lines.append("")
    lines.append("-- Top Donors --")
    for name, total in result.top_donors:
        lines.append(f"  {name:<25}: {total:>15,.2f}")
    lines.append("")
    lines.append("-- Fund Category Breakdown --")
    for category, total in result.category_breakdown.items():
        lines.append(f"  {category:<25}: {total:>15,.2f}")
    lines.append("")
    lines.append("-- Month-over-Month Trend --")
    for month, total, growth in result.monthly_trend:
        arrow = "+" if growth >= 0 else ""
        lines.append(f"  {month}: {total:>15,.2f}   (growth: {arrow}{growth}%)")
    lines.append("")
    lines.append("=" * 60)

    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))

    return path


def _write_chart_report(result: AnalysisResult) -> str:
    """Generates a 2-panel matplotlib figure: monthly trend + category breakdown."""
    if not _HAS_MATPLOTLIB or not result.monthly_trend:
        return ""

    reports_dir = _ensure_reports_dir()
    path = os.path.join(reports_dir, "donation_report.png")

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12, 5))

    months = [m for m, _, _ in result.monthly_trend]
    totals = [t for _, t, _ in result.monthly_trend]
    ax1.plot(months, totals, marker="o", color="#2563eb")
    ax1.set_title("Monthly Donation Trend")
    ax1.set_xlabel("Month")
    ax1.set_ylabel("Total Donations")
    ax1.tick_params(axis="x", rotation=45)
    ax1.grid(True, alpha=0.3)

    categories = list(result.category_breakdown.keys())
    values = list(result.category_breakdown.values())
    ax2.bar(categories, values, color="#16a34a")
    ax2.set_title("Donations by Fund Category")
    ax2.set_xlabel("Category")
    ax2.set_ylabel("Total Donations")
    ax2.tick_params(axis="x", rotation=45)
    ax2.grid(True, axis="y", alpha=0.3)

    fig.tight_layout()
    fig.savefig(path, dpi=150)
    plt.close(fig)

    return path


# ---------------------------------------------------------------------------
# Public entry point used by the C++ embedding layer
# ---------------------------------------------------------------------------
def analyze_donations_json(json_payload: str) -> str:
    """
    Entry point called from C++ via Python.h / pybind11.

    Parameters
    ----------
    json_payload : str
        A JSON array string, e.g.
        '[{"donation_id":1,"donor_id":1,"donor_name":"Ayesha Khan",
           "donor_type":"Individual","amount":5000.0,
           "donation_date":"2026-01-05","category_name":"Disaster Relief"}, ...]'

    Returns
    -------
    str
        A JSON object string containing the computed analytics and the
        file-system paths of the generated text/chart reports. On error,
        returns a JSON object of the form {"error": "<message>"}.
    """
    try:
        raw_records = json.loads(json_payload)
        if not isinstance(raw_records, list):
            raise ValueError("Expected a JSON array of donation records.")

        records = [DonationRecord.from_dict(r) for r in raw_records]
        result = analyze_donations(records)

        result.report_text_path = _write_text_report(result)
        result.report_chart_path = _write_chart_report(result)

        return json.dumps(result.to_dict())

    except Exception as exc:  # noqa: BLE001 - must never raise across the C++ boundary
        return json.dumps({"error": f"{type(exc).__name__}: {exc}"})


# ---------------------------------------------------------------------------
# Standalone CLI usage (useful for testing analytics.py without C++ at all)
# ---------------------------------------------------------------------------
def _main() -> int:
    if len(sys.argv) != 2:
        print("Usage: python analytics.py <donations.json>", file=sys.stderr)
        return 1

    input_path = sys.argv[1]
    if not os.path.isfile(input_path):
        print(f"Error: file not found: {input_path}", file=sys.stderr)
        return 1

    with open(input_path, "r", encoding="utf-8") as f:
        payload = f.read()

    output_json = analyze_donations_json(payload)
    output = json.loads(output_json)

    if "error" in output:
        print(f"Analysis failed: {output['error']}", file=sys.stderr)
        return 1

    print(json.dumps(output, indent=2))
    print(f"\nText report  -> {output['report_text_path']}")
    if output.get("report_chart_path"):
        print(f"Chart report -> {output['report_chart_path']}")
    else:
        print("Chart report -> skipped (matplotlib not installed)")

    return 0


if __name__ == "__main__":
    sys.exit(_main())
