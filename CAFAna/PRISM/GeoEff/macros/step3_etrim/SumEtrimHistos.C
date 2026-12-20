#include <TFile.h>
#include <TH1.h>
#include <TSystemDirectory.h>
#include <TSystemFile.h>
#include <TList.h>
#include <TKey.h>
#include <TString.h>
#include <iostream>
#include <vector>
#include <map>
#include <fstream>
#include <cmath>

// Sum the step 3 (Etrim) histograms of many output files.
//
//   input       a folder (all *.root files in it) or a text file with one ROOT file path per line
//   keywords    histogram names, or name prefixes such as "SelectedEventsTwoDHisto_FDEvt_":
//               every histogram whose name equals or starts with the keyword is added
//   outputFile  the ROOT file to write
//
// The sum of the histograms matching a keyword K is written as
//   K + "0"  if K ends with "_" (e.g. SelectedEventsTwoDHisto_FDEvt_0, the name
//            PlotAllOAPosWithCAFLikeCutClean.C reads), otherwise as K.
// Fixed names make the outputs of several chunks addable with hadd.
//
//   root -l -b -q 'macros/step3_etrim/SumEtrimHistos.C("files.txt", {"SelectedEventsTwoDHisto_FDEvt_", "Oschist_EnuFDEnergy"}, "summed.root")'
std::vector<TString> SumEtrimHistosInputFiles(const TString& input) {
    std::vector<TString> paths;
    if (input.EndsWith(".txt") || input.EndsWith(".list")) {
        std::ifstream in(input.Data());
        std::string line;
        while (std::getline(in, line)) {
            TString l(line.c_str());
            l = l.Strip(TString::kBoth);
            if (l.Length() > 0 && !l.BeginsWith("#")) paths.push_back(l);
        }
        return paths;
    }
    TSystemDirectory dir(input, input);
    TList* files = dir.GetListOfFiles();
    if (!files) return paths;
    TIter next(files);
    TSystemFile* file;
    while ((file = dynamic_cast<TSystemFile*>(next()))) {
        TString fileName = file->GetName();
        if (!file->IsDirectory() && fileName.EndsWith(".root")) paths.push_back(input + "/" + fileName);
    }
    delete files;
    return paths;
}

void SumEtrimHistos(const TString& input, const std::vector<TString>& keywords,
                    const TString& outputFileName = "EtrimSummed_histograms.root") {
    std::vector<TString> paths = SumEtrimHistosInputFiles(input);
    if (paths.empty()) {
        std::cerr << "Error: no input ROOT files found in " << input << std::endl;
        return;
    }
    std::cout << paths.size() << " input files" << std::endl;
    // Map to store summed histograms for each keyword
    std::map<TString, TH1*> summedHistograms;
    std::map<TString, long> nAdded;
    int nFiles = 0, nBadFiles = 0;
    for (const TString& filePath : paths) {
        // Open the ROOT file
        TFile* inputFile = TFile::Open(filePath, "READ");
        if (++nFiles % 100 == 0) std::cout << " file " << nFiles << "/" << paths.size() << ": " << filePath << std::endl;
        if (!inputFile || inputFile->IsZombie()) {
            nBadFiles++;
            std::cerr << "Error: Could not open file " << filePath << std::endl;
            delete inputFile;
            continue;
        }
        // Loop over all objects in the file
        TIter keyList(inputFile->GetListOfKeys());
        TKey* key;
        while ((key = dynamic_cast<TKey*>(keyList()))) {
            // Get the object name
            TString objName = key->GetName();
            // A name written more than once has several cycles in the key list: use only the
            // highest one (what TFile::Get returns), otherwise it would be added twice.
            TKey* latest = inputFile->GetKey(objName);
            if (latest && latest->GetCycle() != key->GetCycle()) continue;
	     //std::cout << "Found object: " << key->GetName() << std::endl;
            // Check if the histogram name matches any of the given keywords
            for (const auto& keyword : keywords) {
                //if (objName.Contains(keyword)) {
		if (objName == keyword || objName.BeginsWith(keyword)){
                    //cout<<" keyword: "<<keyword<<endl;
                    // Retrieve the histogram
                    TH1* hist = dynamic_cast<TH1*>(key->ReadObj());
                    if (!hist) {
                        std::cerr << "Warning: Object " << objName << " is not a histogram." << std::endl;
                        continue;
                    }
                    // Skip histograms with NaN or inf integral
                    double integral = hist->Integral();
                    if (!std::isfinite(integral)) {
                        std::cerr << "Skipping histogram " << objName
                                  << " due to non-finite integral: " << integral << std::endl;
                        delete hist;  // avoid memory leak
                        continue;
                    }
                    // Add the histogram to the corresponding summed histogram
                    if (!summedHistograms[keyword]) {
                        // First time this histogram is encountered for the keyword, clone it to initialize the sum
                        TString sumName = keyword.EndsWith("_") ? keyword + "0" : keyword;
                        summedHistograms[keyword] = dynamic_cast<TH1*>(hist->Clone(sumName));
                        summedHistograms[keyword]->SetTitle(Form("Summed_histo_%s", keyword.Data()));
                        summedHistograms[keyword]->SetDirectory(0); // Detach from the file
                    } else {
                        // Add to the existing summed histogram
                        summedHistograms[keyword]->Add(hist);
                    }
                    nAdded[keyword]++;
                    delete hist;
                }
            }
        }
        // Clean up
        inputFile->Close();
        delete inputFile;
    }
    // Save the summed histograms to a new ROOT file
    TFile outputFile(outputFileName, "RECREATE");
    std::cout << "Writing summed histograms to " << outputFileName << std::endl;
    for (const auto& keyword : keywords) {
        TH1* summedHist = summedHistograms[keyword];
        if (summedHist) {
            summedHist->Write(); // Write each summed histogram
            std::cout << "  " << summedHist->GetName() << ": " << nAdded[keyword] << " histograms added, integral "
                      << summedHist->Integral() << std::endl;
        } else {
            std::cerr << "  Warning: no histogram matched " << keyword << std::endl;
        }
    }
    outputFile.Close();
    std::cout << nFiles << " files read, " << nBadFiles << " could not be opened" << std::endl;
}
