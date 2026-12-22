module CfsCore {

    # Stops only the hosting cFS application; replace with a custom fatal handler if needed
    instance fatalHandler: FPrimeCfs.CfsFatalHandler base id CfsCoreConfig.BASE_ID + 0x07000

}
