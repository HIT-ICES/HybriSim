package PacketRecord "C++ backed packet-record handle helpers"
  annotation(__MWORKS(version="2025b"));

  function CreateRaw
    input Real IpFrom;
    input Real IpTo;
    input Integer PortFrom;
    input Integer PortTo;
    input Integer PkgId;
    input Real PayloadSize;
    input Real Timestamp;
    input Real RequestID;
    input Real PayloadID;
    output Real PkgCred;
  external "C" PkgCred = packet_record_create(
        IpFrom, IpTo, PortFrom, PortTo, PkgId,
        PayloadSize, Timestamp, RequestID, PayloadID) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end CreateRaw;

  function Create
    input Real IpFrom;
    input Real IpTo;
    input Integer PortFrom;
    input Integer PortTo;
    input Integer PkgId;
    input Real PayloadSize;
    input Real Timestamp;
    input Real RequestID;
    input Real PayloadID;
    output Records.NetPackageRecord Pkg;
  algorithm
    Pkg := Records.NetPackageRecord(PkgCred=CreateRaw(
      IpFrom, IpTo, PortFrom, PortTo, PkgId, PayloadSize,
      Timestamp, RequestID, PayloadID));
  end Create;

  function RewriteFieldsInPlaceRaw
    input Real PkgCred;
    input Real IpFrom;
    input Real IpTo;
    input Integer PortFrom;
    input Integer PortTo;
    input Real Timestamp;
    output Real NewPkgCred;
  external "C" NewPkgCred = packet_record_rewrite_fields_in_place(
        PkgCred, IpFrom, IpTo, PortFrom, PortTo, Timestamp) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end RewriteFieldsInPlaceRaw;

  function RewriteFieldsInPlace
    input Records.NetPackageRecord Pkg;
    input Real IpFrom;
    input Real IpTo;
    input Integer PortFrom;
    input Integer PortTo;
    input Real Timestamp;
    output Records.NetPackageRecord NewPkg;
  algorithm
    NewPkg := Records.NetPackageRecord(PkgCred=RewriteFieldsInPlaceRaw(
      Pkg.PkgCred, IpFrom, IpTo, PortFrom, PortTo, Timestamp));
  end RewriteFieldsInPlace;

  function DestroyRaw
    input Real PkgCred;
  external "C" packet_record_destroy(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end DestroyRaw;

  function Destroy
    input Records.NetPackageRecord Pkg;
  algorithm
    DestroyRaw(Pkg.PkgCred);
  end Destroy;

  function IsValidRaw
    input Real PkgCred;
    output Boolean Valid;
  external "C" Valid = packet_record_is_valid(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end IsValidRaw;

  function IsValid
    input Records.NetPackageRecord Pkg;
    output Boolean Valid;
  algorithm
    Valid := Pkg.PkgCred > 0 and IsValidRaw(Pkg.PkgCred);
  end IsValid;

  function GetIpFromRaw
    input Real PkgCred;
    output Real Value;
  external "C" Value = packet_record_get_ip_from(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetIpFromRaw;

  function GetIpFrom
    input Records.NetPackageRecord Pkg;
    output Real Value;
  algorithm
    Value := GetIpFromRaw(Pkg.PkgCred);
  end GetIpFrom;

  function GetIpToRaw
    input Real PkgCred;
    output Real Value;
  external "C" Value = packet_record_get_ip_to(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetIpToRaw;

  function GetIpTo
    input Records.NetPackageRecord Pkg;
    output Real Value;
  algorithm
    Value := GetIpToRaw(Pkg.PkgCred);
  end GetIpTo;

  function GetPortFromRaw
    input Real PkgCred;
    output Integer Value;
  external "C" Value = packet_record_get_port_from(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetPortFromRaw;

  function GetPortFrom
    input Records.NetPackageRecord Pkg;
    output Integer Value;
  algorithm
    Value := GetPortFromRaw(Pkg.PkgCred);
  end GetPortFrom;

  function GetPortToRaw
    input Real PkgCred;
    output Integer Value;
  external "C" Value = packet_record_get_port_to(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetPortToRaw;

  function GetPortTo
    input Records.NetPackageRecord Pkg;
    output Integer Value;
  algorithm
    Value := GetPortToRaw(Pkg.PkgCred);
  end GetPortTo;

  function GetPkgIdRaw
    input Real PkgCred;
    output Integer Value;
  external "C" Value = packet_record_get_pkg_id(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetPkgIdRaw;

  function GetPkgId
    input Records.NetPackageRecord Pkg;
    output Integer Value;
  algorithm
    Value := GetPkgIdRaw(Pkg.PkgCred);
  end GetPkgId;

  function GetPayloadSizeRaw
    input Real PkgCred;
    output Real Value;
  external "C" Value = packet_record_get_payload_size(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetPayloadSizeRaw;

  function GetPayloadSize
    input Records.NetPackageRecord Pkg;
    output Real Value;
  algorithm
    Value := GetPayloadSizeRaw(Pkg.PkgCred);
  end GetPayloadSize;

  function GetTimestampRaw
    input Real PkgCred;
    output Real Value;
  external "C" Value = packet_record_get_timestamp(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetTimestampRaw;

  function GetTimestamp
    input Records.NetPackageRecord Pkg;
    output Real Value;
  algorithm
    Value := GetTimestampRaw(Pkg.PkgCred);
  end GetTimestamp;

  function GetRequestIDRaw
    input Real PkgCred;
    output Real Value;
  external "C" Value = packet_record_get_request_id(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetRequestIDRaw;

  function GetRequestID
    input Records.NetPackageRecord Pkg;
    output Real Value;
  algorithm
    Value := GetRequestIDRaw(Pkg.PkgCred);
  end GetRequestID;

  function GetPayloadIDRaw
    input Real PkgCred;
    output Real Value;
  external "C" Value = packet_record_get_payload_id(PkgCred) 
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetPayloadIDRaw;

  function GetPayloadID
    input Records.NetPackageRecord Pkg;
    output Real Value;
  algorithm
    Value := GetPayloadIDRaw(Pkg.PkgCred);
  end GetPayloadID;

  function GetFieldsRaw
    input Real PkgCred;
    output Boolean Ok;
    output Real IpFrom;
    output Real IpTo;
    output Integer PortFrom;
    output Integer PortTo;
    output Integer PkgId;
    output Real PayloadSize;
    output Real Timestamp;
    output Real RequestID;
    output Real PayloadID;
  external "C" Ok = packet_record_get_fields(
      PkgCred, IpFrom, IpTo, PortFrom, PortTo, PkgId,
      PayloadSize, Timestamp, RequestID, PayloadID)
    annotation(Library="hybrisim_runtime",
      LibraryDirectory="modelica://hybrisim/Library/bin");
  end GetFieldsRaw;

  function GetFields
    input Records.NetPackageRecord Pkg;
    output Boolean Ok;
    output Real IpFrom;
    output Real IpTo;
    output Integer PortFrom;
    output Integer PortTo;
    output Integer PkgId;
    output Real PayloadSize;
    output Real Timestamp;
    output Real RequestID;
    output Real PayloadID;
  algorithm
    (Ok, IpFrom, IpTo, PortFrom, PortTo, PkgId,
      PayloadSize, Timestamp, RequestID, PayloadID) :=
      GetFieldsRaw(Pkg.PkgCred);
  end GetFields;

end PacketRecord;
