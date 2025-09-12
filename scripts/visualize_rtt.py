#!/usr/bin/env python3

import matplotlib.pyplot as plt
import numpy as np
import re

def parse_log_file(log_path):
    data = []

    with open(log_path, 'r') as f:
        content = f.read()

    # Pattern to match test sections
    pattern = r'>>> Testing ([^\n]+)\nFreq: (\d+) Hz, Payload: (\d+) bytes, Samples: (\d+)\n\nRTT stats \(nanoseconds\):\nMin : (\d+)\np05 : (\d+)\np25 : (\d+)\np50 : (\d+)\np75 : (\d+)\np95 : (\d+)\nMax : (\d+)'

    matches = re.findall(pattern, content)

    for match in matches:
        middleware, freq, payload, samples, min_rtt, p05, p25, p50, p75, p95, max_rtt = match
        data.append({
            'middleware': middleware,
            'frequency': int(freq),
            'payload': int(payload),
            'samples': int(samples),
            'min': int(min_rtt) / 1000,  # Convert to microseconds
            'p05': int(p05) / 1000,
            'p25': int(p25) / 1000,
            'p50': int(p50) / 1000,
            'p75': int(p75) / 1000,
            'p95': int(p95) / 1000,
            'max': int(max_rtt) / 1000
        })

    return data


def filter_outliers(config_data, outlier_threshold=10.0):
    """
    Filter out middlewares that are extreme outliers based on p95 values.
    An outlier is defined as having p95 > outlier_threshold * median_p95
    Returns: (filtered_data, removed_middlewares)
    """
    if len(config_data) <= 2:
        return config_data, []

    p95_values = [entry['p95'] for entry in config_data]
    median_p95 = np.median(p95_values)

    filtered_data = []
    removed_middlewares = []

    for entry in config_data:
        if entry['p95'] <= outlier_threshold * median_p95:
            filtered_data.append(entry)
        else:
            removed_middlewares.append(entry['middleware'])

    if removed_middlewares:
        freq = config_data[0]['frequency']
        payload = config_data[0]['payload']
        if payload >= 1048576:
            payload_str = f"{payload // 1048576}MB"
        elif payload >= 1024:
            payload_str = f"{payload // 1024}KB"
        else:
            payload_str = f"{payload} bytes"
        print(f"Filtered out outliers from {freq} Hz, {payload_str}: {', '.join(removed_middlewares)} (p95 > {outlier_threshold:.1f}x median)")

    return (filtered_data if filtered_data else config_data), removed_middlewares


def create_visualizations(data):
    # Group data by configuration
    configs = {}
    for entry in data:
        key = (entry['frequency'], entry['payload'])
        if key not in configs:
            configs[key] = []
        configs[key].append(entry)

    colors = {
        'rmwc': '#1f77b4',
        'rmwz': '#ff7f0e',
        'rmwf': '#2ca02c',
        'rclz': '#d62728',
        'rosz': '#9467bd',
    }

    # Dynamically generate plot configurations from actual data
    plot_configs = []
    config_removed_middlewares = {}

    for (freq, payload) in sorted(configs.keys()):
        if payload >= 1048576:  # 1MB or larger
            payload_str = f"{payload // 1048576}MB"
        elif payload >= 1024:  # 1KB or larger
            payload_str = f"{payload // 1024}KB"
        else:
            payload_str = f"{payload} bytes"

        # Check for outliers to include in title
        config_data = configs.get((freq, payload), [])
        _, removed_middlewares = filter_outliers(config_data)
        config_removed_middlewares[(freq, payload)] = removed_middlewares

        title = f"{freq} Hz, {payload_str}"
        if removed_middlewares:
            title += f" (excluded: {', '.join(removed_middlewares)})"

        plot_configs.append(((freq, payload), title))

    # Create subplots dynamically based on number of configurations
    num_configs = len(plot_configs)
    if num_configs == 0:
        print("No data found to visualize")
        return None

    # Calculate optimal subplot layout
    if num_configs == 1:
        rows, cols = 1, 1
    elif num_configs <= 4:
        rows, cols = 2, 2
    elif num_configs <= 6:
        rows, cols = 2, 3
    else:
        rows = int(np.ceil(np.sqrt(num_configs)))
        cols = int(np.ceil(num_configs / rows))

    fig, axes = plt.subplots(rows, cols, figsize=(5*cols, 6*rows))
    fig.suptitle('ROS Middleware RTT Performance Comparison', fontsize=16)

    # Handle single subplot case
    if num_configs == 1:
        axes = [axes]
    elif rows == 1 or cols == 1:
        axes = axes.flatten()
    else:
        axes = axes.flatten()

    for idx, ((freq, payload), title) in enumerate(plot_configs):
        if idx >= len(axes):
            break
        ax = axes[idx]

        config_data = configs.get((freq, payload), [])
        if not config_data:
            continue

        # Filter out extreme outliers for this configuration
        config_data, _ = filter_outliers(config_data)

        middlewares = [entry['middleware'] for entry in config_data]
        box_data = []
        positions = []
        labels = []
        colors_list = []

        for i, entry in enumerate(config_data):
            mw = entry['middleware']
            # Create box plot data using standard quartile approach
            # Box: p25 to p75, whiskers: p05 to p95
            box_data.append([entry['p05'], entry['p25'], entry['p50'], entry['p75'], entry['p95']])
            positions.append(i)
            labels.append(mw)
            colors_list.append(colors.get(mw, '#333333'))

        # Set y-axis limits based on p95 to avoid extreme outliers dominating
        max_p95 = max([entry['p95'] for entry in config_data])
        min_p05 = min([entry['p05'] for entry in config_data])

        # Add 20% margin above p95 and below p05
        y_max = max_p95 * 1.2
        y_min = max(0, min_p05 * 0.8)

        # Create boxplot
        bp = ax.boxplot(box_data, positions=positions, widths=0.6, patch_artist=True,
                       showfliers=False, whis=[0, 100])

        ax.set_ylim(y_min, y_max)

        # Color the boxes
        for patch, color in zip(bp['boxes'], colors_list):
            patch.set_facecolor(color)
            patch.set_alpha(0.7)

        # Set colors for other elements
        for element in ['whiskers', 'fliers', 'medians', 'caps']:
            plt.setp(bp[element], color='black')

        ax.set_title(title, fontsize=12, pad=10)
        ax.set_xlabel('Middleware')
        ax.set_ylabel('RTT (microseconds)')
        ax.set_xticks(positions)
        ax.set_xticklabels(labels)
        ax.grid(True, alpha=0.3)

        # Use log scale if values span orders of magnitude
        if max_p95 / min_p05 > 100:
            ax.set_yscale('log')
            # Recalculate y-limits for log scale
            ax.set_ylim(y_min, y_max)

    # Hide empty subplots
    for idx in range(len(plot_configs), len(axes)):
        axes[idx].set_visible(False)

    plt.tight_layout()
    plt.savefig('rtt_comparison.png', dpi=300, bbox_inches='tight')
    print("Plot saved to: rtt_comparison.png")

    # Create summary statistics table
    print("\nSummary Statistics (microseconds):")
    print("=" * 80)
    for (freq, payload), title in plot_configs:
        print(f"\n{title}:")
        print("-" * 40)
        config_data = configs.get((freq, payload), [])
        # Apply the same outlier filtering for consistency
        config_data, removed_middlewares = filter_outliers(config_data)
        for entry in config_data:
            print(f"{entry['middleware']:5s}: p05={entry['p05']:6.1f} p25={entry['p25']:6.1f} p50={entry['p50']:6.1f} p75={entry['p75']:6.1f} p95={entry['p95']:6.1f}")

        # Show excluded middlewares in summary
        if removed_middlewares:
            print(f"Excluded due to outliers: {', '.join(removed_middlewares)}")

    return fig

if __name__ == "__main__":
    import sys

    if len(sys.argv) != 2:
        print("Usage: python visualize_rtt.py <log_file>")
        sys.exit(1)

    log_file = sys.argv[1]

    data = parse_log_file(log_file)
    create_visualizations(data)
