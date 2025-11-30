from pathlib import Path
from PIL import Image
import subprocess

input_dir = Path("pcb_renders")
output_dir = Path("pcb_renders_webp")
output_dir.mkdir(exist_ok=True)

target_size = 720  # Square output size

for png_file in input_dir.glob("*.png"):
    with Image.open(png_file) as img:
        img = img.convert("RGBA")

        # Crop to non-transparent bounding box
        bbox = img.getbbox()
        if not bbox:
            print(f"⚠Skipped empty image: {png_file.name}")
            continue

        # Add 10% padding
        left, upper, right, lower = bbox
        width = right - left
        height = lower - upper
        pad_x = int(width * 0.10)
        pad_y = int(height * 0.10)
        padded_box = (
            max(0, left - pad_x),
            max(0, upper - pad_y),
            min(img.width, right + pad_x),
            min(img.height, lower + pad_y)
        )
        img = img.crop(padded_box)

        # Expand to square
        new_size = max(img.width, img.height)
        square_img = Image.new("RGBA", (new_size, new_size), (0, 0, 0, 0))
        offset = ((new_size - img.width) // 2, (new_size - img.height) // 2)
        square_img.paste(img, offset)

        # Resize
        resized = square_img.resize((target_size, target_size), Image.LANCZOS)

        # Save to temporary WebP
        webp_path = output_dir / (png_file.stem + ".webp")
        temp_path = webp_path.with_suffix(".tmp.webp")
        resized.save(temp_path, format="WEBP")  # default quality

        # Optimize using cwebp
        try:
            subprocess.run([
                "cwebp", "-m", "6", "-z", "9", "-mt", "-quiet",
                str(temp_path), "-o", str(webp_path)
            ], check=True)
            temp_path.unlink()  # remove temp after successful optimization
            print(f"{png_file.name} → {webp_path.name} (optimized)")
        except subprocess.CalledProcessError:
            print(f"Optimization failed for {webp_path.name}, using unoptimized version")
            temp_path.rename(webp_path)
