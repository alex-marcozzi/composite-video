echo "Deploying built application to the Pico..."
PICO_PATH="/mnt/e"
if ls $PICO_PATH > /dev/null 2>&1; then
    echo "Pico directory reachable. Continuing."
else
    echo "Pico directory not reachable. Attempting to mount it."
    if mount -t drvfs E: /mnt/e > /dev/null 2>&1; then
        echo "Successfully mounted pico. Continuing."
    else
        echo "Failed to mount, pico may not be available. Exiting."
        exit 1
    fi
fi

echo "Copying .uf2 file to $PICO_PATH..."
UF2_FILENAME=$(find ./build -name "*.uf2")
if cp $UF2_FILENAME $PICO_PATH; then
    echo "Done."
else
    echo "Failed to copy fil $UF2_FILENAME to $PICO_PATH. Exiting."
    exit 1
fi