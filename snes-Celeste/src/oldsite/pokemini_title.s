; The end of the cartridge header, after that of pokemini_start.s.

	.area HEADER
	.ascii "OLD SITE"
	.db 0, 0, 0, 0              ; the title is padded to 12
	.ascii "2P"
	.db 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
