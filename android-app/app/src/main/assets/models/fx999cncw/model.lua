do
	local buttons = {}
	local function generate(px, py, w, h, nx, ny, sx, sy, code)
		local cp = 1
		for iy = 0, ny - 1 do
			for ix = 0, nx - 1 do
				table.insert(buttons, {px + ix*sx, py + iy*sy, w, h, code[cp], code[cp+1]})
				cp = cp + 2
			end
		end
	end
	-- Refer to https://wiki.libsdl.org/SDL_Keycode for key names.
	emu:model({
		model_name = "fx-999CN CW",
		interface_image_path = "interface.png",
		rom_path = "rom.bin",
		hardware_id = 5,
		real_hardware = 1,
		csr_mask = 0x000F,
		pd_value = 0x00,
		rsd_interface = {0, 0, 404, 776, 0, 0},
		rsd_pixel = { 58, 158,  1,  1, 100, 159},
		rsd_lcd_rect = { 75, 159, 244, 82},
		rsd_s     = { 83, 779, 12, 10,  81, 142},
		rsd_math  = { 97, 779, 19, 10,  95, 142},
		rsd_d     = {118, 779, 11, 10, 116, 142},
		rsd_r     = {130, 779, 12, 10, 128, 142},
		rsd_g     = {141, 779, 11, 10, 139, 142},
		rsd_fix   = {154, 779, 18, 10, 152, 142},
		rsd_sci   = {173, 779, 18, 10, 171, 142},
		rsd_e     = {193, 779, 12, 10, 191, 142},
		rsd_cmplx = {205, 779,  7, 10, 203, 142},
		rsd_angle = {214, 779,  9, 10, 212, 142},
		rsd_wdown = {226, 779,  9, 10, 224, 142},
		rsd_verify = {237, 779, 11, 10, 235, 142},
		rsd_left  = {251, 779,  8, 10, 249, 142},
		rsd_down  = {261, 779,  8, 10, 259, 142},
		rsd_up    = {271, 779, 12, 10, 269, 142},
		rsd_right = {282, 779,  8, 10, 280, 142},
		rsd_pause = {295, 779, 13, 10, 293, 142},
		rsd_sun   = {309, 779, 12, 10, 307, 142},
		ink_colour = {30, 52, 90},
		button_map = buttons
	})
	generate( 47, 542, 46, 45, 5, 4, 64, 53, {
		0x02, 'Keypad 7', 0x12, 'Keypad 8', 0x22, 'Keypad 9', 0x32, 'Backspace', 0x42, 'Space',
		0x01, 'Keypad 4', 0x11, 'Keypad 5', 0x21, 'Keypad 6', 0x31, 'Keypad *' , 0x41, 'Keypad /',
		0x00, 'Keypad 1', 0x10, 'Keypad 2', 0x20, 'Keypad 3', 0x30, 'Keypad +', 0x40, 'Keypad -',
		0x64, 'Keypad 0', 0x63, 'Keypad .', 0x62, '/', 0x61, 'Right Shift' , 0x60, 'Return',
	})
	generate( 51, 450, 33, 33, 6, 2, 52, 45, {
		0x04, 'A', 0x14, 'S', 0x24, 'D', 0x34, 'J', 0x44, 'K', 0x54, 'L',
		0x03, 'Z', 0x13, 'X', 0x23, 'C', 0x33, 'B', 0x43, 'N', 0x53, 'M',
	})
	generate( 51, 349, 33, 33, 6, 1, 52, 0, {
		0x06, 'Left Shift', 0x16, 'Escape', 0x26, 'Left', 0x36, '\\', 0x46, 'Right', 0x56, 'PageDown',
	})
	generate( 51, 404, 33, 33, 3, 1, 53, 0, {0x05, 'Q', 0x15, 'W', 0x25, 'E',})
	generate(259, 404, 33, 33, 2, 1, 53, 0, {0x45, 'O', 0x55, 'P',})
	generate(209, 397, 32, 32, 1, 1,  0,  0, {0x35, 'Down',})
	generate(103, 302, 33, 33, 1, 1,  0,  0, {0x17, 'Home',})
	generate(207, 303, 33, 33, 1, 1,  0,  0, {0x37, 'Up',})
	generate(311, 302, 33, 33, 1, 1,  0,  0, {0x57, 'PageUp',})
	generate( 54, 302, 29, 29, 1, 1, 0, 0, {0xFF, 'F1'})
end
