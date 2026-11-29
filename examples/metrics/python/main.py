import libstb as stb

original = stb.Image.open("chelsea.png")

# Three ways to damage a picture.
copies = {
    "jpeg quality 90": stb.Image.decode(original.to_jpg(quality=90)),
    "jpeg quality 20": stb.Image.decode(original.to_jpg(quality=20)),
    "gaussian blur 2": stb.gaussian_blur(original, 2.0),
}

print("copy: MAE, MSE, PSNR, SSIM")
for name, copy in copies.items():
    mae = stb.mae(original, copy)  # the mean absolute difference, in levels
    mse = stb.mse(original, copy)  # the mean squared difference
    psnr = stb.psnr(original, copy)  # the peak signal to noise ratio, in dB: higher is closer
    ssim = stb.ssim(original, copy)  # structural similarity, 1 for identical pictures
    print(f"{name}: {mae:.2f}, {mse:.1f}, {psnr:.1f} dB, {ssim:.3f}")
