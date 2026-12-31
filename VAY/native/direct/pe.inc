static void inspect(const wchar_t* path){
 FILE* raw=_wfopen(path,L"rb");require(raw,"Cannot read executable");
 struct Guard{FILE* f;~Guard(){fclose(f);}} guard{raw};
 fseek(raw,0,SEEK_END);long bytes=ftell(raw);rewind(raw);
 IMAGE_DOS_HEADER dos={};IMAGE_NT_HEADERS pe={};
 require(fread(&dos,sizeof dos,1,raw)==1&&dos.e_magic==IMAGE_DOS_SIGNATURE&&dos.e_lfanew>0,"Missing DOS header");
 require(!fseek(raw,dos.e_lfanew,SEEK_SET)&&fread(&pe,sizeof pe,1,raw)==1&&pe.Signature==IMAGE_NT_SIGNATURE,"Missing PE header");
 auto& f=pe.FileHeader;auto& h=pe.OptionalHeader;
 require(f.Machine==(sizeof(void*)==8?IMAGE_FILE_MACHINE_AMD64:IMAGE_FILE_MACHINE_I386)&&h.Magic==IMAGE_NT_OPTIONAL_HDR_MAGIC&&
   f.SizeOfOptionalHeader==sizeof(h)&&(f.Characteristics&IMAGE_FILE_EXECUTABLE_IMAGE)&&!(f.Characteristics&IMAGE_FILE_DLL)&&
   h.NumberOfRvaAndSizes>IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR&&!h.DataDirectory[IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress,"Expected native executable matching the toolchain");
 bool entry=false;unsigned code=0;
 for(unsigned i=0;i<f.NumberOfSections;i++){
  IMAGE_SECTION_HEADER section={};require(fread(&section,sizeof section,1,raw)==1,"Truncated section table");
  if(section.SizeOfRawData)require((unsigned long long)section.PointerToRawData+section.SizeOfRawData<=(unsigned long long)bytes,"Section exceeds file size");
  if(section.Characteristics&IMAGE_SCN_MEM_EXECUTE){
   code+=section.SizeOfRawData;
   if(h.AddressOfEntryPoint>=section.VirtualAddress&&h.AddressOfEntryPoint-section.VirtualAddress<section.SizeOfRawData)entry=true;
  }
 }
 require(entry&&code,"Missing native machine code entry point");
 printf("%s | entry RVA 0x%lx | executable sections %u bytes | file %ld bytes\n",sizeof(void*)==8?"PE32+ x64":"PE32 x86",h.AddressOfEntryPoint,code,bytes);
}
