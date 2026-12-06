README for PiSCSI

PiSCSI Client for Macintosh inserts a disk image into a PiSCSI emulated drive (such as its CD-ROM drive) right from your Mac, without a web browser.

PiSCSI is a Raspberry Pi board that emulates SCSI devices for vintage computers. Its project page is https://github.com/PiSCSI/piscsi


WHAT YOU NEED

- A 68K Macintosh (68030 or later) with System 7 and Open Transport TCP/IP.
- A PiSCSI on the same network, with its remote interface turned on (TCP port 6868 by default).


WHAT IS ON THIS DISK

- PiSCSI: the application. Copy it to your hard disk.
- PiSCSI Strip: a Control Strip module. To use it, drag it into the "Control Strip Modules" folder inside your System Folder, then restart.
- README for PiSCSI: this file.


GETTING STARTED

1. Open PiSCSI and choose Preferences... from the File menu. Type your PiSCSI's host name or IP address, and its password if it has one.
2. Choose Reload from the File menu. PiSCSI gets the list of drives and disk images from your PiSCSI.
3. Choose Insert Image... from the File menu. Pick a drive and an image, and click Insert.

If the drive already has a disc in it, first drag the disc's icon to the Trash in the Finder, then insert the new image. Force Eject removes the disc without telling the Mac, which may then keep asking for it; use it only when the Finder cannot eject the disc.


THE CONTROL STRIP MODULE

Click PiSCSI's icon in the Control Strip to see a menu with your drives, the images for the selected drive, and Reload. Choose an image to insert it. The PiSCSI application does the work: it opens if it isn't running, and goes back behind your other windows when it is done.


MORE INFORMATION

The project page has the source code, the list of changes and help for problems: https://github.com/juliogblabla/piscsi-client-mac

PiSCSI Client for Macintosh is distributed under the BSD 3-Clause license.
