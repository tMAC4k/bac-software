#!/bin/bash

# Create output directory
output_dir="$(pwd)/pcb_renders"
mkdir -p "$output_dir"

# Read PCB file paths
while IFS= read -r pcb_file; do
    if [[ -f "$pcb_file" ]]; then
        board_name=$(basename "$pcb_file" .kicad_pcb)
        output_path="${output_dir}/${board_name}.png"
        echo "🔧 Rendering: $board_name → $output_path"

        kicad-cli pcb render \
            --output "$output_path" \
            --width 2160 \
            --height 2160 \
            --rotate "22.5,-22.5,0" \
            --light-side-elevation 90 \
            --zoom 0.8 \
            "$pcb_file"
    else
        echo "File not found: $pcb_file"
    fi
done < pcb_files.txt
