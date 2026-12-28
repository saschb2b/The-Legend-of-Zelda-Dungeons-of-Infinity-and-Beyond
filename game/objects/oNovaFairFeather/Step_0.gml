if (Up > 0) {
    Timer++;
    Up = max(Up - 0.24, 0);
    x += Drift + 0.45 * sin(Timer * 0.10);
    image_index = 4 * Look + (Timer div 9) mod 4;
} else if (++Lies > 80) instance_destroy();
