# Reference generator

`Cospas406.*` and `DspCommon.*` come unchanged from the SARGen exercise signal
generator (GPL-3.0-or-later). They build first-generation 406 MHz frames and
their FM Biphase-L / PM ±1.1 rad bursts independently of SARGate's decoder, so
the tests check the decoder against a separate implementation of C/S T.001.
They are only compiled into the test programs.
